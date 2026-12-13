/*
 * zimcheck -- m5tab5/main/zim.c and zim_text.c on a host, against a real
 * file: its name and rows, a prefix search, one page as text, and
 * (with --all) every row's page read and reduced, for ASan to watch,
 * and a digest of every title, redirect and text, to compare two builds.
 *
 *   zimcheck <file.zim> [word] [--all]
 *
 * SPDX-License-Identifier: MIT
 */
#include "zim.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* FNV-1a, 64 bits: a digest of what the reader gives, to compare runs. */
static uint64_t fnv(uint64_t h, const void* p, size_t n) {
    const unsigned char* b = p;
    for (size_t i = 0; i < n; i++)
        h = (h ^ b[i]) * 0x100000001b3ull;
    return h;
}

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: zimcheck <file.zim> [word] [--all]\n");
        return 2;
    }
    const char* word = argc > 2 && strcmp(argv[2], "--all") ? argv[2] : NULL;
    const int all = !strcmp(argv[argc - 1], "--all");
    char err[160];
    double t0 = now();
    zim_t* z = zim_open(argv[1], err, sizeof err);
    if (!z) {
        printf("refused: %s\n", err);
        return 1;
    }
    printf("%s: %u rows, opened in %.0f ms\n", zim_name(z), zim_rows(z), (now() - t0) * 1000);
    char title[512], to[512];
    int red;
    for (uint32_t r = 1; r < zim_rows(z); r++) { /* rows in byte order */
        char prev[512];
        if (zim_row(z, r - 1, prev, sizeof prev, NULL, NULL, 0) ||
            zim_row(z, r, title, sizeof title, NULL, NULL, 0)) {
            printf("row %u: read error\n", r);
            goto fail;
        }
        if (strcmp(prev, title) > 0) {
            printf("rows out of order at %u: '%s' > '%s'\n", r, prev, title);
            goto fail;
        }
        if (r > 20000 && !all)
            break;
    }
    if (word) {
        uint32_t r = zim_lower_bound(z, word);
        printf("lower_bound(%s) = %u\n", word, r);
        for (uint32_t i = r; i < r + 6 && i < zim_rows(z); i++) {
            zim_row(z, i, title, sizeof title, &red, to, sizeof to);
            printf("  %s%s%s\n", title, red ? " -> " : "", red ? to : "");
        }
        size_t len;
        char* page = zim_row_page(z, r, &len, title, sizeof title);
        if (!page) {
            printf("page: read error\n");
            goto fail;
        }
        char* text = zim_html_text(page, len);
        printf("---- %s (%zu bytes of HTML, %zu of text)\n%s\n----\n", title, len, strlen(text), text);
        free(page);
        free(text);
    }
    if (all) {
        t0 = now();
        size_t html = 0, text = 0;
        uint64_t digest = 0xcbf29ce484222325ull;
        uint32_t redirects = 0;
        for (uint32_t r = 0; r < zim_rows(z); r++) {
            if (zim_row(z, r, title, sizeof title, &red, to, sizeof to)) {
                printf("row %u: read error\n", r);
                goto fail;
            }
            redirects += red != 0;
            digest = fnv(digest, title, strlen(title) + 1);
            digest = fnv(digest, red ? to : "", (red ? strlen(to) : 0) + 1);
            size_t len;
            char* page = zim_row_page(z, r, &len, title, sizeof title);
            if (!page) {
                printf("row %u: page read error\n", r);
                goto fail;
            }
            char* t = zim_html_text(page, len);
            if (!t) {
                free(page);
                goto fail;
            }
            html += len;
            text += strlen(t);
            digest = fnv(digest, t, strlen(t) + 1);
            free(page);
            free(t);
        }
        printf(
            "every page read: %zu MB of HTML, %zu MB of text, %.1f s\n", html >> 20, text >> 20, now() - t0);
        /* zim_rows, zim_row and zim_html_text's output, every row */
        printf("%u redirects, digest %016llx\n", redirects, (unsigned long long)digest);
    }
    zim_close(z);
    return 0;
fail:
    zim_close(z);
    return 1;
}
