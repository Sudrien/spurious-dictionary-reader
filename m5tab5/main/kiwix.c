/*
 * kiwix.c -- see kiwix.h.
 *
 * SPDX-License-Identifier: MIT
 */
#include "kiwix.h"

#include <string.h>

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

/* memmem, which newlib's box libc may not answer, over [p, end). */
static const char *find(const char *p, const char *end, const char *s)
{
    const size_t k = strlen(s);
    if (k == 0) return p;
    for (; p + k <= end; p++) {
        if (*p == s[0] && memcmp(p, s, k) == 0) return p;
    }
    return NULL;
}

/* Copy [s, e) into out, entities decoded, cut to cap, spaces at either
 * end dropped. */
static void copy_text(char *out, size_t cap, const char *s, const char *e)
{
    static const struct { const char *ent; char c; } ents[] = {
        { "&lt;", '<' }, { "&gt;", '>' }, { "&quot;", '"' }, { "&apos;", '\'' },
        { "&#39;", '\'' }, { "&amp;", '&' },
    };
    while (s < e && (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t')) s++;
    while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '\t')) e--;
    size_t o = 0;
    while (s < e && o + 1 < cap) {
        char c = *s++;
        if (c == '&') {
            for (size_t i = 0; i < sizeof ents / sizeof ents[0]; i++) {
                const size_t k = strlen(ents[i].ent);
                if ((size_t)(e - (s - 1)) >= k && memcmp(s - 1, ents[i].ent, k) == 0) {
                    c = ents[i].c;
                    s += k - 1;
                    break;
                }
            }
        }
        out[o++] = c;
    }
    /* never half a UTF-8 character at the cut */
    if (o + 1 >= cap) {
        while (o > 0 && ((unsigned char)out[o - 1] & 0xC0) == 0x80) o--;
        if (o > 0 && ((unsigned char)out[o - 1] & 0xC0) == 0xC0) o--;
    }
    out[o] = 0;
}

/* The text of the first <tag>...</tag> in [p, end): an element opened as
 * "<tag>" or "<tag " -- not "<tagname" -- and not self-closed. */
static void element(char *out, size_t cap, const char *p, const char *end, const char *tag)
{
    out[0] = 0;
    char open[32] = "<", close[34] = "</";
    const size_t k = strlen(tag);
    if (k + 3 > sizeof open) return;
    memcpy(open + 1, tag, k + 1);
    memcpy(close + 2, tag, k);
    close[2 + k] = '>';
    close[3 + k] = 0;
    for (const char *at = find(p, end, open); at; at = find(at + 1, end, open)) {
        const char next = at + 1 + k < end ? at[1 + k] : 0;
        if (next != '>' && next != ' ') continue;
        const char *gt = find(at, end, ">");
        if (!gt || gt[-1] == '/') return;
        const char *c = find(gt, end, close);
        if (!c) return;
        copy_text(out, cap, gt + 1, c);
        return;
    }
}

/* name="value" in the tag [p, end), into out; false if absent. */
static bool attribute(char *out, size_t cap, const char *p, const char *end, const char *name)
{
    char key[24] = " ";
    const size_t k = strlen(name);
    if (k + 4 > sizeof key) return false;
    memcpy(key + 1, name, k);
    memcpy(key + 1 + k, "=\"", 3);
    const char *at = find(p, end, key);
    if (!at) {
        out[0] = 0;
        return false;
    }
    const char *s = at + strlen(key);
    const char *q = find(s, end, "\"");
    if (!q) {
        out[0] = 0;
        return false;
    }
    copy_text(out, cap, s, q);
    return true;
}

static bool ends_with(const char *s, const char *tail)
{
    const size_t a = strlen(s), b = strlen(tail);
    return a >= b && memcmp(s + a - b, tail, b) == 0;
}

static void entry(const char *p, const char *end, kiwix_entry_t *e)
{
    memset(e, 0, sizeof *e);
    element(e->title, sizeof e->title, p, end, "title");
    element(e->name, sizeof e->name, p, end, "name");
    element(e->flavour, sizeof e->flavour, p, end, "flavour");
    element(e->lang, sizeof e->lang, p, end, "language");
    element(e->date, sizeof e->date, p, end, "dc:issued");     /* the date of "2026-10-01T00:00:00Z" */
    for (const char *l = find(p, end, "<link"); l; l = find(l + 1, end, "<link")) {
        const char *gt = find(l, end, ">");
        if (!gt) break;
        char rel[64];
        if (!attribute(rel, sizeof rel, l, gt, "rel") ||
            strcmp(rel, "http://opds-spec.org/acquisition/open-access") != 0)
            continue;
        if (!attribute(e->url, sizeof e->url, l, gt, "href")) continue;
        if (ends_with(e->url, ".meta4")) e->url[strlen(e->url) - 6] = 0;
        char len[24];
        if (attribute(len, sizeof len, l, gt, "length")) {
            uint64_t v = 0;
            for (const char *c = len; *c >= '0' && *c <= '9'; c++) v = v * 10 + (uint64_t)(*c - '0');
            e->size = v;
        }
    }
}

size_t kiwix_parse(const char *buf, size_t n, kiwix_entry_t *out, int max, int *count)
{
    const char *end = buf + n;
    const char *used = buf;
    for (const char *at = find(buf, end, "<entry>"); at;) {
        const char *close = find(at, end, "</entry>");
        if (!close) break;
        const char *stop = close + 8;
        if (*count < max) {
            kiwix_entry_t *e = &out[*count];
            entry(at, close, e);
            char file[128];
            if (e->url[0] && kiwix_file(e, file, sizeof file)) (*count)++;
        }
        used = stop;
        at = find(stop, end, "<entry>");
    }
    return (size_t)(used - buf);
}

bool kiwix_catalog_url(char *out, size_t cap, const char *category)
{
    static const char a[] = "https://library.kiwix.org/catalog/v2/entries?category=";
    static const char b[] = "&count=-1";
    const size_t la = sizeof a - 1, lc = strlen(category), lb = sizeof b - 1;
    if (la + lc + lb + 1 > cap) return false;
    memcpy(out, a, la);
    memcpy(out + la, category, lc);
    memcpy(out + la + lc, b, lb + 1);
    return true;
}

bool kiwix_file(const kiwix_entry_t *e, char *out, size_t cap)
{
    const char *s = strrchr(e->url, '/');
    s = s ? s + 1 : e->url;
    size_t k = strcspn(s, "?#");
    if (k < 5 || k + 1 > cap || memcmp(s + k - 4, ".zim", 4) != 0) return false;
    for (size_t i = 0; i < k; i++) {
        if (s[i] == '/' || s[i] == '\\' || (unsigned char)s[i] < 0x20) return false;
    }
    if (s[0] == '.') return false;
    memcpy(out, s, k);
    out[k] = 0;
    return true;
}

/* v / 10^p to one decimal place (tenths) */
void kiwix_size(uint64_t bytes, char *out, size_t cap)
{
    const char *unit;
    uint64_t div;
    bool tenth;
    if (bytes >= 1000000000ull) { unit = " GB"; div = 1000000000ull; tenth = true; }
    else if (bytes >= 1000000ull) { unit = " MB"; div = 1000000ull; tenth = false; }
    else { unit = " kB"; div = 1000ull; tenth = false; }
    char tmp[32];
    size_t o = 0;
    uint64_t whole, frac = 0;
    if (tenth) {
        const uint64_t t = (bytes * 10 + div / 2) / div;
        whole = t / 10;
        frac = t % 10;
    } else {
        whole = (bytes + div / 2) / div;
    }
    char digits[24];
    int nd = 0;
    do { digits[nd++] = (char)('0' + whole % 10); whole /= 10; } while (whole);
    while (nd) tmp[o++] = digits[--nd];
    if (tenth) { tmp[o++] = '.'; tmp[o++] = (char)('0' + frac); }
    for (const char *u = unit; *u; u++) tmp[o++] = *u;
    tmp[o] = 0;
    if (cap == 0) return;
    const size_t k = o < cap - 1 ? o : cap - 1;
    memcpy(out, tmp, k);
    out[k] = 0;
}

static bool has(const char *hay, const char *w, size_t k)
{
    for (; *hay; hay++) {
        size_t i = 0;
        while (i < k && hay[i] && lower((unsigned char)hay[i]) == lower((unsigned char)w[i])) i++;
        if (i == k) return true;
    }
    return false;
}

bool kiwix_match(const kiwix_entry_t *e, const char *q)
{
    while (*q) {
        while (*q == ' ') q++;
        if (!*q) break;
        size_t k = 0;
        while (q[k] && q[k] != ' ') k++;
        if (!has(e->title, q, k) && !has(e->name, q, k) && !has(e->flavour, q, k) && !has(e->lang, q, k))
            return false;
        q += k;
    }
    return true;
}
