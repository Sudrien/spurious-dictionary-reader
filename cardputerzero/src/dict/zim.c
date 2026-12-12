/*
 * zim.c -- see zim.h. The file's layout (openZIM, major 5 and 6):
 *
 *   header, 80 bytes, little endian
 *   MIME type list    NUL-terminated strings, an empty one ends it
 *   URL pointer list  entryCount u64: each entry's directory entry, in
 *                     (namespace, url) order
 *   title pointer list entryCount u32 into the URL list, in (namespace,
 *                     title) order; absent (all ones) in newer files
 *   cluster pointers  clusterCount u64; a cluster ends where the next
 *                     begins, the last at the checksum
 *   directory entry   u16 mime (0xffff a redirect), u8 parameter length,
 *                     char namespace, u32 revision, then u32 redirect
 *                     target, or u32 cluster and u32 blob; url, title
 *                     (empty: the url), each NUL terminated
 *   cluster           u8 info: low 4 bits compression (1 none, 4 xz, 5
 *                     zstd), 0x10 extended (u64 offsets, not u32); then,
 *                     uncompressed, the blob offsets, the first of which
 *                     says how many there are, and the blobs
 *
 * SPDX-License-Identifier: MIT
 */
#include "zim.h"

#include "sd_io.h"

#ifndef ZIM_NO_LZMA
#include <lzma.h>
#endif
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <zstd.h>
#include <zstd_errors.h>

#define ZIM_MAGIC 0x044D495Au
#define NO_POS UINT64_MAX
#define REDIRECT 0xffffu
#define MAX_HOPS 16
/* src: chosen. Kiwix's clusters are written at about 2 MB uncompressed
 * (2,097,130 the largest in wiktionary_en-simple_all_nopic_2026-10);
 * a cluster claiming far more than this is a damaged file. */
#define MAX_CLUSTER (256u << 20)

/* src: chosen. A directory entry is read this many bytes at a time:
 * 16 of header, then the url and the title, each NUL terminated. Kiwix's
 * titles are short; a longer one is cut. */
#define DIRENT_READ 1200

typedef struct {
    uint16_t mime;
    char ns;
    uint32_t target;  /* a redirect's */
    uint32_t cluster; /* else */
    uint32_t blob;
    char url[512];
    char title[512]; /* the url when the entry has none */
} dirent_t;

/* Nothing large is on the stack: the Tab5 runs this on its main task,
 * 8 KB, which 0010 found the hard way. The read buffer and the entries
 * a call needs are here instead -- one call at a time, as stardict.c. */
struct zim {
    sd_file_t* f;
    uint64_t size;
    uint32_t entries, clusters;
    uint64_t url_ptr, title_ptr, cluster_ptr, checksum;
    char name[128];
    /* The rows, URL-list indices in title order: read from the file
     * (4 bytes each at rows_at) when the listing is stored uncompressed,
     * as Kiwix stores it, or an old file's title list; else held. */
    uint64_t rows_at;
    uint32_t* rows;
    uint32_t nrows;
    /* The last cluster inflated: consecutive reads share one. */
    uint32_t cached;
    uint8_t* cdata;
    size_t clen;
    bool extended;
    ZSTD_DCtx* zstd;
    size_t zstd_cap; /* the largest buffer a cluster has needed */
    uint8_t raw[DIRENT_READ];
    dirent_t probe;  /* a binary search's */
    dirent_t entry;  /* the entry asked for */
    dirent_t target; /* where it redirects */
};

static uint16_t le16(const uint8_t* p) {
    return (uint16_t)(p[0] | p[1] << 8);
}
static uint32_t le32(const uint8_t* p) {
    return le16(p) | (uint32_t)le16(p + 2) << 16;
}
static uint64_t le64(const uint8_t* p) {
    return le32(p) | (uint64_t)le32(p + 4) << 32;
}

/* A string into n bytes, cut short if need be (not mid-character),
 * always terminated: snprintf's "%s" without its stack, which newlib's
 * printf has a kilobyte or more of. */
static void copy_cut(char* dst, size_t n, const char* src, size_t len) {
    if (!n)
        return;
    if (len >= n) {
        len = n - 1;
        while (len > 0 && ((unsigned char)src[len] & 0xC0) == 0x80)
            len--;
    }
    memcpy(dst, src, len);
    dst[len] = 0;
}

static void copy_str(char* dst, size_t n, const char* src) {
    copy_cut(dst, n, src, strlen(src));
}

static void fail(char* err, size_t n, const char* msg) {
    if (err && n)
        copy_str(err, n, msg);
}

static bool read_at(zim_t* z, uint64_t off, void* dst, size_t len) {
    return sd_file_read(z->f, off, len, dst) == len;
}

static bool url_ptr(zim_t* z, uint32_t i, uint64_t* out) {
    uint8_t b[8];
    if (i >= z->entries || !read_at(z, z->url_ptr + (uint64_t)i * 8, b, 8))
        return false;
    *out = le64(b);
    return *out < z->size;
}

static bool cluster_span(zim_t* z, uint32_t c, uint64_t* start, uint64_t* end) {
    uint8_t b[16];
    if (c >= z->clusters)
        return false;
    if (c + 1 < z->clusters) {
        if (!read_at(z, z->cluster_ptr + (uint64_t)c * 8, b, 16))
            return false;
        *start = le64(b);
        *end = le64(b + 8);
    }
    else {
        if (!read_at(z, z->cluster_ptr + (uint64_t)c * 8, b, 8))
            return false;
        *start = le64(b);
        *end = z->checksum ? z->checksum : z->size;
    }
    return *start < *end && *end <= z->size;
}

static bool dirent_at(zim_t* z, uint32_t i, dirent_t* d) {
    uint64_t at;
    if (!url_ptr(z, i, &at))
        return false;
    uint8_t* b = z->raw;
    size_t want = sizeof z->raw;
    if (at + want > z->size)
        want = (size_t)(z->size - at);
    if (want < 12 || sd_file_read(z->f, at, want, b) != want)
        return false;
    d->mime = le16(b);
    d->ns = (char)b[3];
    size_t p;
    if (d->mime == REDIRECT) {
        d->target = le32(b + 8);
        p = 12;
    }
    else {
        if (want < 16)
            return false;
        d->cluster = le32(b + 8);
        d->blob = le32(b + 12);
        p = 16;
    }
    const uint8_t *u = b + p, *end = b + want;
    const uint8_t* u0 = memchr(u, 0, (size_t)(end - u));
    if (!u0)
        return false;
    copy_cut(d->url, sizeof d->url, (const char*)u, (size_t)(u0 - u));
    const uint8_t* t = u0 + 1;
    const uint8_t* t0 = t < end ? memchr(t, 0, (size_t)(end - t)) : NULL;
    if (t0 && t0 > t)
        copy_cut(d->title, sizeof d->title, (const char*)t, (size_t)(t0 - t));
    else
        copy_str(d->title, sizeof d->title, d->url);
    return true;
}

/* ---- clusters ----------------------------------------------------------- */

/* A cluster decodes in one call, ZSTD_decompressDCtx straight into a
 * buffer big enough for it, which zstd then uses as its window: no window
 * buffer besides. libzim records neither a frame's size nor a small window
 * (wiktionary_en-simple_all_nopic_2026-10: size unknown, window 8 MB), so
 * zstd's streaming decoder would allocate 8 MB of window besides the
 * cluster -- too much beside the Tab5's box. Instead the buffer starts at
 * the largest cluster seen so far, 4 MB at first (Kiwix's are about 2 MB
 * decoded), and doubles when zstd says it is too small; the result is
 * trimmed to its size. */
static uint8_t* inflate_zstd(zim_t* z, const uint8_t* in, size_t n, size_t* out_len) {
    if (!z->zstd && !(z->zstd = ZSTD_createDCtx()))
        return NULL;
    size_t cap = z->zstd_cap ? z->zstd_cap : (size_t)4 << 20;
    for (;;) {
        uint8_t* out = malloc(cap);
        if (!out)
            return NULL;
        const size_t r = ZSTD_decompressDCtx(z->zstd, out, cap, in, n);
        if (!ZSTD_isError(r)) {
            if (cap > z->zstd_cap)
                z->zstd_cap = cap;
            uint8_t* fit = realloc(out, r ? r : 1);
            *out_len = r;
            return fit ? fit : out;
        }
        free(out);
        if (ZSTD_getErrorCode(r) != ZSTD_error_dstSize_tooSmall || cap >= MAX_CLUSTER)
            return NULL;
        cap *= 2;
    }
}

#ifndef ZIM_NO_LZMA
static uint8_t* inflate_xz(const uint8_t* in, size_t n, size_t* out_len) {
    lzma_stream s = LZMA_STREAM_INIT;
    if (lzma_stream_decoder(&s, UINT64_MAX, 0) != LZMA_OK)
        return NULL;
    size_t cap = 1 << 21;
    uint8_t* out = malloc(cap);
    s.next_in = in;
    s.avail_in = n;
    while (out) {
        if (s.total_out == cap) {
            if (cap >= MAX_CLUSTER)
                break;
            uint8_t* t = realloc(out, cap * 2);
            if (!t)
                break;
            out = t;
            cap *= 2;
        }
        s.next_out = out + s.total_out;
        s.avail_out = cap - (size_t)s.total_out;
        lzma_ret r = lzma_code(&s, LZMA_FINISH);
        if (r == LZMA_STREAM_END) {
            *out_len = (size_t)s.total_out;
            lzma_end(&s);
            return out;
        }
        if (r != LZMA_OK)
            break;
    }
    lzma_end(&s);
    free(out);
    return NULL;
}
#endif

static bool load_cluster(zim_t* z, uint32_t c) {
    if (z->cdata && z->cached == c)
        return true;
    free(z->cdata);
    z->cdata = NULL;
    uint64_t start, end;
    if (!cluster_span(z, c, &start, &end) || end - start > MAX_CLUSTER)
        return false;
    size_t n = (size_t)(end - start);
    uint8_t* raw = malloc(n);
    if (!raw || !read_at(z, start, raw, n)) {
        free(raw);
        return false;
    }
    const uint8_t info = raw[0];
    size_t len = 0;
    uint8_t* data = NULL;
    switch (info & 0x0f) {
    case 0:
    case 1:
        len = n - 1;
        data = malloc(len ? len : 1);
        if (data)
            memcpy(data, raw + 1, len);
        break;
    case 4:
#ifndef ZIM_NO_LZMA
        data = inflate_xz(raw + 1, n - 1, &len);
#endif
        break;
    case 5:
        data = inflate_zstd(z, raw + 1, n - 1, &len);
        break;
    default:
        break; /* 2 zlib, 3 bzip2: before 2012, never in Kiwix's */
    }
    free(raw);
    if (!data)
        return false;
    z->cdata = data;
    z->clen = len;
    z->cached = c;
    z->extended = (info & 0x10) != 0;
    return true;
}

/* Blob b of cluster c, pointed at inside the cache: valid until the next
 * cluster is loaded. */
static const uint8_t* blob(zim_t* z, uint32_t c, uint32_t b, size_t* len) {
    if (!load_cluster(z, c))
        return NULL;
    const size_t w = z->extended ? 8 : 4;
    if (z->clen < w)
        return NULL;
    const uint64_t first = z->extended ? le64(z->cdata) : le32(z->cdata);
    if (first % w || first > z->clen || first < w)
        return NULL;
    const uint64_t count = first / w - 1; /* the last offset ends the last blob */
    if (b >= count)
        return NULL;
    const uint8_t* p = z->cdata + (size_t)b * w;
    const uint64_t s = z->extended ? le64(p) : le32(p);
    const uint64_t e = z->extended ? le64(p + w) : le32(p + w);
    if (s > e || e > z->clen)
        return NULL;
    *len = (size_t)(e - s);
    return z->cdata + s;
}

/* ---- lookups ------------------------------------------------------------ */

/* The URL-list index of (ns, url), or UINT32_MAX. */
static uint32_t find_url(zim_t* z, char ns, const char* url) {
    uint32_t lo = 0, hi = z->entries;
    dirent_t* d = &z->probe;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (!dirent_at(z, mid, d))
            return UINT32_MAX;
        int c = (unsigned char)d->ns - (unsigned char)ns;
        if (!c)
            c = strcmp(d->url, url);
        if (!c)
            return mid;
        if (c < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return UINT32_MAX;
}

/* An entry's data, following redirects, its last entry left in
 * z->entry; malloc'd, NUL terminated. */
static char* entry_data(zim_t* z, uint32_t i, size_t* len) {
    dirent_t* d = &z->entry;
    for (int hop = 0; hop < MAX_HOPS; hop++) {
        if (!dirent_at(z, i, d))
            return NULL;
        if (d->mime != REDIRECT) {
            size_t n;
            const uint8_t* p = blob(z, d->cluster, d->blob, &n);
            if (!p)
                return NULL;
            char* out = malloc(n + 1);
            if (!out)
                return NULL;
            memcpy(out, p, n);
            out[n] = 0;
            if (len)
                *len = n;
            return out;
        }
        i = d->target;
    }
    return NULL;
}

char* zim_metadata(zim_t* z, const char* name) {
    const uint32_t i = find_url(z, 'M', name);
    return i == UINT32_MAX ? NULL : entry_data(z, i, NULL);
}

/* Row r's URL-list index; false on a read error. */
static bool row_index(zim_t* z, uint32_t r, uint32_t* out) {
    if (r >= z->nrows)
        return false;
    if (z->rows) {
        *out = z->rows[r];
        return true;
    }
    uint8_t b[4];
    if (!read_at(z, z->rows_at + (uint64_t)r * 4, b, 4))
        return false;
    *out = le32(b);
    return *out < z->entries;
}

/* Where blob b of an uncompressed cluster c lies in the file, read from
 * its offsets there; false if the cluster is compressed (or damaged). */
static bool stored_blob(zim_t* z, uint32_t c, uint32_t b, uint64_t* at, uint64_t* len) {
    uint64_t start, end;
    uint8_t info;
    if (!cluster_span(z, c, &start, &end) || !read_at(z, start, &info, 1))
        return false;
    if ((info & 0x0f) > 1)
        return false;
    const uint64_t w = info & 0x10 ? 8 : 4;
    const uint64_t body = start + 1, body_len = end - start - 1;
    uint8_t o[16];
    if ((uint64_t)b * w + 2 * w > body_len || !read_at(z, body + (uint64_t)b * w, o, (size_t)(2 * w)))
        return false;
    const uint64_t s = w == 8 ? le64(o) : le32(o);
    const uint64_t e = w == 8 ? le64(o + 8) : le32(o + 4);
    if (s > e || e > body_len)
        return false;
    *at = body + s;
    *len = e - s;
    return true;
}

/* The rows from X/listing/titleOrdered/v1, read in place if it is stored
 * uncompressed (as Kiwix stores it: 2 MB for Simple English Wiktionary,
 * tens of MB for Wikipedia), held if not; false if there is none. */
static bool rows_from_listing(zim_t* z) {
    uint32_t i = find_url(z, 'X', "listing/titleOrdered/v1");
    if (i == UINT32_MAX)
        return false;
    for (int hop = 0; hop < MAX_HOPS && z->probe.mime == REDIRECT; hop++) {
        i = z->probe.target;
        if (!dirent_at(z, i, &z->probe))
            return false;
    }
    if (z->probe.mime == REDIRECT)
        return false;
    uint64_t at, len;
    if (stored_blob(z, z->probe.cluster, z->probe.blob, &at, &len)) {
        z->rows_at = at;
        z->nrows = (uint32_t)(len / 4);
        return true;
    }
    size_t n;
    char* data = entry_data(z, i, &n);
    if (!data)
        return false;
    z->nrows = (uint32_t)(n / 4);
    z->rows = malloc(z->nrows ? z->nrows * sizeof *z->rows : 1);
    if (!z->rows) {
        free(data);
        return false;
    }
    for (uint32_t r = 0; r < z->nrows; r++)
        z->rows[r] = le32((const uint8_t*)data + r * 4);
    free(data);
    return true;
}

/* An older file: the title pointer list's run of namespace 'A', found by
 * binary search (the list is in namespace order) and read in place. */
static bool rows_from_title_list(zim_t* z) {
    if (z->title_ptr == NO_POS || z->title_ptr + (uint64_t)z->entries * 4 > z->size)
        return false;
    z->rows_at = z->title_ptr;
    z->nrows = z->entries;
    uint32_t lo = 0, hi = z->entries, e; /* first with ns >= 'A' */
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (!row_index(z, mid, &e) || !dirent_at(z, e, &z->probe))
            return false;
        if ((unsigned char)z->probe.ns < 'A')
            lo = mid + 1;
        else
            hi = mid;
    }
    const uint32_t first = lo;
    hi = z->entries; /* first with ns > 'A' */
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (!row_index(z, mid, &e) || !dirent_at(z, e, &z->probe))
            return false;
        if ((unsigned char)z->probe.ns <= 'A')
            lo = mid + 1;
        else
            hi = mid;
    }
    z->rows_at = z->title_ptr + (uint64_t)first * 4;
    z->nrows = lo - first;
    return true;
}

#ifdef ZIM_NO_LZMA
static bool uses_xz(zim_t* z) {
    uint32_t i;
    for (uint32_t r = 0; r < z->nrows && r < 8; r++) {
        if (!row_index(z, r, &i) || !dirent_at(z, i, &z->probe))
            return false;
        for (int hop = 0; hop < MAX_HOPS && z->probe.mime == REDIRECT; hop++)
            if (!dirent_at(z, z->probe.target, &z->probe))
                return false;
        if (z->probe.mime == REDIRECT)
            continue;
        uint64_t start, end;
        uint8_t info;
        if (!cluster_span(z, z->probe.cluster, &start, &end) || !read_at(z, start, &info, 1))
            return false;
        return (info & 0x0f) == 4;
    }
    return false;
}
#endif

zim_t* zim_open(const char* path, char* err, size_t err_len) {
    zim_t* z = calloc(1, sizeof *z);
    if (!z) {
        fail(err, err_len, "out of memory");
        return NULL;
    }
    z->cached = UINT32_MAX;
    if (!(z->f = sd_file_open(path))) {
        fail(err, err_len, "cannot open the file");
        goto bad;
    }
    z->size = sd_file_size(z->f);
    uint8_t h[80];
    if (z->size < sizeof h || !read_at(z, 0, h, sizeof h)) {
        fail(err, err_len, "shorter than a ZIM header");
        goto bad;
    }
    if (le32(h) != ZIM_MAGIC) {
        fail(err, err_len, "not a ZIM file");
        goto bad;
    }
    const uint16_t major = le16(h + 4);
    if (major != 5 && major != 6) {
        fail(err, err_len, "a ZIM version this reader does not know");
        goto bad;
    }
    z->entries = le32(h + 24);
    z->clusters = le32(h + 28);
    z->url_ptr = le64(h + 32);
    z->title_ptr = le64(h + 40);
    z->cluster_ptr = le64(h + 48);
    z->checksum = le64(h + 72);
    if (z->url_ptr + (uint64_t)z->entries * 8 > z->size ||
        z->cluster_ptr + (uint64_t)z->clusters * 8 > z->size || z->checksum > z->size) {
        fail(err, err_len, "its pointer lists run past the end (truncated?)");
        goto bad;
    }

    if (!rows_from_listing(z) && !rows_from_title_list(z)) {
        fail(err, err_len, "no title index");
        goto bad;
    }
#ifdef ZIM_NO_LZMA
    /* Built without xz (the Tab5): a file that uses it is refused now,
     * with the reason, rather than failing on every page. Its first
     * article's cluster says which it is. */
    if (uses_xz(z)) {
        fail(err,
             err_len,
             "compressed with xz, an older ZIM; this build reads zstd, as Kiwix's files are now");
        goto bad;
    }
#endif
    char* title = zim_metadata(z, "Title");
    if (title && title[0]) {
        copy_str(z->name, sizeof z->name, title);
    }
    else {
        const char* base = strrchr(path, '/');
        base = base ? base + 1 : path;
        copy_str(z->name, sizeof z->name, base);
        char* dot = strrchr(z->name, '.');
        if (dot)
            *dot = 0;
    }
    free(title);
    return z;
bad:
    zim_close(z);
    return NULL;
}

void zim_close(zim_t* z) {
    if (!z)
        return;
    sd_file_close(z->f);
    free(z->rows);
    free(z->cdata);
    ZSTD_freeDCtx(z->zstd);
    free(z);
}

const char* zim_name(const zim_t* z) {
    return z->name;
}
uint32_t zim_rows(const zim_t* z) {
    return z->nrows;
}

int zim_row(zim_t* z, uint32_t r, char* buf, size_t len, int* is_redirect, char* to, size_t to_len) {
    uint32_t i;
    dirent_t* d = &z->entry;
    if (!row_index(z, r, &i) || !dirent_at(z, i, d))
        return -1;
    copy_str(buf, len, d->title);
    if (is_redirect)
        *is_redirect = d->mime == REDIRECT;
    if (to && to_len) {
        to[0] = 0;
        if (d->mime == REDIRECT && dirent_at(z, d->target, &z->target))
            copy_str(to, to_len, z->target.title);
    }
    return 0;
}

uint32_t zim_lower_bound(zim_t* z, const char* key) {
    uint32_t lo = 0, hi = z->nrows, i;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (!row_index(z, mid, &i) || !dirent_at(z, i, &z->probe))
            return z->nrows;
        if (strcmp(z->probe.title, key) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

char* zim_row_page(zim_t* z, uint32_t r, size_t* len, char* title, size_t title_len) {
    uint32_t i;
    if (!row_index(z, r, &i))
        return NULL;
    char* page = entry_data(z, i, len);
    if (page && title && title_len)
        copy_str(title, title_len, z->entry.title);
    return page;
}
