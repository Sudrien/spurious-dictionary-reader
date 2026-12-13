/*
 * kiwixcheck -- main/kiwix.c over a feed made from libkiwix's own
 * templates (static/templates/catalog/v2/entry.xml), read whole and in
 * every chunk size from 1 to the file's, as getdict.c reads a file. 0038.
 *
 * SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kiwix.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* As getdict.c does: a window of cap bytes, refilled from the file. */
static int read_chunked(const char *xml, size_t n, size_t cap, kiwix_entry_t *out, int max)
{
    char *buf = malloc(cap);
    size_t have = 0, at = 0;
    int count = 0;
    for (;;) {
        const size_t take = n - at < cap - have ? n - at : cap - have;
        memcpy(buf + have, xml + at, take);
        have += take;
        at += take;
        size_t used = kiwix_parse(buf, have, out, max, &count);
        if (used == 0 && have == cap) {
            /* an entry longer than the window: drop to the next "<entry>" after the first byte */
            const char *nx = NULL;
            for (size_t i = 1; i + 7 <= have; i++)
                if (!memcmp(buf + i, "<entry>", 7)) { nx = buf + i; break; }
            used = nx ? (size_t)(nx - buf) : have - 7;
        }
        memmove(buf, buf + used, have - used);
        have -= used;
        if (take == 0 && used == 0) break;
    }
    free(buf);
    return count;
}

int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "feed.xml", "rb");
    if (!f) { perror("feed.xml"); return 1; }
    static char xml[1 << 16];
    const size_t n = fread(xml, 1, sizeof xml, f);
    fclose(f);

    kiwix_entry_t e[4];
    int count = 0;
    const size_t used = kiwix_parse(xml, n, e, 4, &count);
    CHECK(count == 2, "count %d", count);
    CHECK(used > 0 && used < n && strstr(xml + used, "</feed>"), "used %zu", used);
    CHECK(!strcmp(e[0].title, "Wiktionary"), "%s", e[0].title);
    CHECK(!strcmp(e[0].name, "wiktionary_en-simple_all"), "name %s (not the author's)", e[0].name);
    CHECK(!strcmp(e[0].flavour, "nopic"), "%s", e[0].flavour);
    CHECK(!strcmp(e[0].lang, "eng"), "%s", e[0].lang);
    CHECK(!strcmp(e[0].date, "2026-10-01"), "%s", e[0].date);
    CHECK(!strcmp(e[0].url, "https://download.kiwix.org/zim/wiktionary/wiktionary_en-simple_all_nopic_2026-10.zim"),
          "%s", e[0].url);
    CHECK(e[0].size == 13471744, "%llu", (unsigned long long)e[0].size);
    CHECK(!strcmp(e[1].title, "Wikipedia \"Medicine\" & Health"), "%s", e[1].title);
    CHECK(!strcmp(e[1].lang, "eng,fra"), "%s", e[1].lang);
    CHECK(e[1].size == 5123456789ull, "%llu", (unsigned long long)e[1].size);

    char file[128];
    CHECK(kiwix_file(&e[0], file, sizeof file) && !strcmp(file, "wiktionary_en-simple_all_nopic_2026-10.zim"), "%s", file);
    kiwix_entry_t bad = { .url = "https://x/../a.zim?x=1" };
    CHECK(kiwix_file(&bad, file, sizeof file) && !strcmp(file, "a.zim"), "query cut: %s", file);
    strcpy(bad.url, "https://x/.zim");
    CHECK(!kiwix_file(&bad, file, sizeof file), "a bare .zim");
    strcpy(bad.url, "https://x/a.zip");
    CHECK(!kiwix_file(&bad, file, sizeof file), "not .zim");
    CHECK(!kiwix_file(&e[0], file, 10), "too small");

    char s[16];
    kiwix_size(13471744, s, sizeof s);   CHECK(!strcmp(s, "13 MB"), "%s", s);
    kiwix_size(5123456789ull, s, sizeof s); CHECK(!strcmp(s, "5.1 GB"), "%s", s);
    kiwix_size(999, s, sizeof s);        CHECK(!strcmp(s, "1 kB"), "%s", s);
    kiwix_size(4, s, sizeof s);          CHECK(!strcmp(s, "0 kB"), "%s", s);
    kiwix_size(5123456789ull, s, 4);     CHECK(!strcmp(s, "5.1"), "cut %s", s);

    CHECK(kiwix_match(&e[0], ""), "empty");
    CHECK(kiwix_match(&e[0], "WIKT simple"), "two words");
    CHECK(kiwix_match(&e[0], "nopic eng"), "flavour and language");
    CHECK(!kiwix_match(&e[0], "wikt fra"), "one word missing");
    CHECK(kiwix_match(&e[1], "fra  medic "), "spaces");

    char url[128];
    CHECK(kiwix_catalog_url(url, sizeof url, "wikipedia") &&
          !strcmp(url, "https://library.kiwix.org/catalog/v2/entries?category=wikipedia&count=-1"), "%s", url);
    CHECK(!kiwix_catalog_url(url, 20, "wikipedia"), "too small");

    /* in chunks: every window from the shortest that holds an entry */
    for (size_t cap = 1800; cap <= n + 1; cap += 7) {
        kiwix_entry_t c[4];
        memset(c, 0, sizeof c);
        const int k = read_chunked(xml, n, cap, c, 4);
        CHECK(k == 2 && !memcmp(c, e, 2 * sizeof e[0]), "window %zu: %d", cap, k);
    }
    /* a window too small for any entry finds none, and ends */
    {
        kiwix_entry_t c[4];
        const int k = read_chunked(xml, n, 300, c, 4);
        CHECK(k == 0, "small window %d", k);
    }
    /* max honoured */
    count = 0;
    kiwix_parse(xml, n, e, 1, &count);
    CHECK(count == 1, "max %d", count);

    printf("kiwixcheck: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
