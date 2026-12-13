/*
 * kiwix.h -- Kiwix's library feed (library.kiwix.org's OPDS,
 * /catalog/v2/entries) read into a list of ZIM files to download. 0038.
 *
 * The CardputerZero's net/kiwix_catalog.cpp (0034) in C, for the Tab5's
 * box: no C++, no ctype, no snprintf. The feed is read from a file in
 * pieces, so kiwix_parse() takes what a buffer holds and says how much
 * of it it used: every whole <entry>...</entry>. An entry's acquisition
 * link is <file>.zim.meta4 (a Metalink); the ZIM is the same URL without
 * .meta4, which download.kiwix.org redirects to a mirror.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char     title[64];     /* "Wiktionary" */
    char     name[64];      /* "wiktionary_en_all" */
    char     flavour[16];   /* "nopic", "maxi", "mini", or "" */
    char     lang[16];      /* ISO 639-3, "eng"; "eng,fra" for several */
    char     date[11];      /* dc:issued's date, "2026-10-01" */
    char     url[256];      /* the .zim */
    uint64_t size;          /* bytes, from the link's length; 0 unknown */
} kiwix_entry_t;

/*
 * The whole entries in buf[0, n): each with a .zim to download goes to
 * out[*count] while *count < max (the rest are read and dropped). Returns
 * the bytes used -- up to just past the last </entry> -- so the caller
 * moves the rest to the front and reads more after it. An entry too long
 * for the buffer is the caller's to skip: if nothing is used and the
 * buffer is full, drop up to the next <entry> after the first.
 */
size_t kiwix_parse(const char *buf, size_t n, kiwix_entry_t *out, int max, int *count);

/* The feed for one category, every entry: "https://library.kiwix.org
 * /catalog/v2/entries?category=wiktionary&count=-1". False if it did not
 * fit. */
bool kiwix_catalog_url(char *out, size_t cap, const char *category);

/* The .zim's file name, from the url: what follows the last '/', before
 * any '?' or '#'. False if it did not fit or does not end ".zim". */
bool kiwix_file(const kiwix_entry_t *e, char *out, size_t cap);

/* "7.9 GB", "540 MB", "12 kB": decimal, as Kiwix shows them. */
void kiwix_size(uint64_t bytes, char *out, size_t cap);

/* Whether every word of q (spaces between) is in the title, the name,
 * the flavour or the language, ASCII letters matched without case. An
 * empty q matches everything. */
bool kiwix_match(const kiwix_entry_t *e, const char *q);

#ifdef __cplusplus
}
#endif
