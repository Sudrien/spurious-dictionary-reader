/*
 * ime.c -- see ime.h. 0044.
 *
 * SPDX-License-Identifier: MIT
 */
#include "ime.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "esp_log.h"
#include "feckless_keyboard.h"
#include "storage.h"
#include "storage_io.h"

static const char *TAG = "ime";

const kbd_ime_file_t *ime_for_layout(uint8_t layout)
{
    if (layout == KBD_LAYOUT_JA) return &kbd_ime_files[0];
    if (layout == KBD_LAYOUT_ZH) return &kbd_ime_files[1];
    return NULL;
}

/* The card if there is one, else the drive: getdict.c's choice. */
static storage_id_t vol(void)
{
    if (storage_present(STORAGE_SD)) return STORAGE_SD;
    if (storage_present(STORAGE_USB)) return STORAGE_USB;
    return STORAGE_COUNT;
}

bool ime_path(const kbd_ime_file_t *f, char *out, size_t cap)
{
    const storage_id_t v = vol();
    if (!f || v >= STORAGE_COUNT) return false;
    const int n = snprintf(out, cap, "%s" IME_SUBDIR "/%s", storage_mount_path(v), f->name);
    return n > 0 && (size_t)n < cap;
}

bool ime_ready(const kbd_ime_file_t *f)
{
    char p[160];
    struct stat st;
    if (!ime_path(f, p, sizeof p)) return false;
    storage_io_acquire(STORAGE_IO_BACKGROUND);
    const bool ok = stat(p, &st) == 0 && st.st_size == (off_t)f->size;
    storage_io_release();
    return ok;
}

/* ---- SHA-256: Errant Moving Map's fonts.c's (its 0063), which says why
 * not the box's PSA: one call takes at most 64 KB, and these are MBs. ---- */

typedef struct {
    uint32_t h[8];
    uint64_t len;
    uint8_t blk[64];
    size_t n;
} sha256_t;

static const uint32_t K256[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha256_block(sha256_t *c, const uint8_t *p)
{
    uint32_t w[64], a, b, d, e, f, g, h, cc;
    for (int i = 0; i < 16; i++)
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        const uint32_t s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const uint32_t s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = c->h[0]; b = c->h[1]; cc = c->h[2]; d = c->h[3];
    e = c->h[4]; f = c->h[5]; g = c->h[6]; h = c->h[7];
    for (int i = 0; i < 64; i++) {
        const uint32_t t1 = h + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + ((e & f) ^ (~e & g)) + K256[i] + w[i];
        const uint32_t t2 = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + ((a & b) ^ (a & cc) ^ (b & cc));
        h = g; g = f; f = e; e = d + t1; d = cc; cc = b; b = a; a = t1 + t2;
    }
    c->h[0] += a; c->h[1] += b; c->h[2] += cc; c->h[3] += d;
    c->h[4] += e; c->h[5] += f; c->h[6] += g; c->h[7] += h;
}

static void sha256_init(sha256_t *c)
{
    static const uint32_t iv[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    memcpy(c->h, iv, sizeof iv);
    c->len = 0;
    c->n = 0;
}

static void sha256_update(sha256_t *c, const uint8_t *p, size_t n)
{
    c->len += n;
    while (n) {
        if (c->n == 0 && n >= 64) {
            sha256_block(c, p);
            p += 64;
            n -= 64;
            continue;
        }
        const size_t k = 64 - c->n < n ? 64 - c->n : n;
        memcpy(c->blk + c->n, p, k);
        c->n += k;
        p += k;
        n -= k;
        if (c->n == 64) {
            sha256_block(c, c->blk);
            c->n = 0;
        }
    }
}

static void sha256_final(sha256_t *c, uint8_t out[32])
{
    const uint64_t bits = c->len * 8;
    uint8_t pad[72] = { 0x80 };
    const size_t padn = (c->n < 56 ? 56 : 120) - c->n;
    for (int i = 0; i < 8; i++) pad[padn + i] = (uint8_t)(bits >> (56 - 8 * i));
    sha256_update(c, pad, padn + 8);
    for (int i = 0; i < 8; i++) {
        out[4 * i] = (uint8_t)(c->h[i] >> 24);
        out[4 * i + 1] = (uint8_t)(c->h[i] >> 16);
        out[4 * i + 2] = (uint8_t)(c->h[i] >> 8);
        out[4 * i + 3] = (uint8_t)c->h[i];
    }
}

bool ime_file_ok(const char *path, const kbd_ime_file_t *f)
{
    static uint8_t buf[16 * 1024];          /* the box's, not a stack's */
    sha256_t c;
    sha256_init(&c);
    size_t total = 0;
    storage_io_acquire(STORAGE_IO_BACKGROUND);
    FILE *fp = fopen(path, "rb");
    storage_io_release();
    if (!fp) return false;
    for (;;) {
        storage_io_acquire(STORAGE_IO_BACKGROUND);
        const size_t r = fread(buf, 1, sizeof buf, fp);
        storage_io_release();
        if (!r) break;
        sha256_update(&c, buf, r);
        total += r;
    }
    fclose(fp);
    uint8_t h[32];
    sha256_final(&c, h);
    const bool ok = total == f->size && memcmp(h, f->sha256, sizeof h) == 0;
    if (!ok) ESP_LOGW(TAG, "%s: %u bytes, not %s's %lu or its sha256", path, (unsigned)total, f->name,
                      (unsigned long)f->size);
    return ok;
}

/* ---- the lookup --------------------------------------------------------- */

static FILE *s_f;
static const kbd_ime_file_t *s_open;
static uint32_t s_gen;

int ime_lookup(void *ctx, const char *key, char *out, size_t cap)
{
    const kbd_ime_file_t *f = ctx;
    if (s_f && (s_open != f || s_gen != storage_generation())) {
        fclose(s_f);
        s_f = NULL;
    }
    if (!s_f) {
        char p[160];
        if (!ime_ready(f) || !ime_path(f, p, sizeof p)) return 0;
        storage_io_acquire(STORAGE_IO_BACKGROUND);
        s_f = fopen(p, "rb");
        storage_io_release();
        if (!s_f) return 0;
        s_open = f;
        s_gen = storage_generation();
    }
    storage_io_acquire(STORAGE_IO_PREFETCH);
    const int n = kbd_ime_lookup(s_f, (long)f->size, key, out, cap);
    storage_io_release();
    return n;
}
