/*
 * zim.h -- an openZIM file (Kiwix's .zim) read as a dictionary: its
 * articles by title, a redirect as a synonym, an article's HTML.
 *
 * Plain C over ../m5tab5/main/sd_io.h, as stardict.c is, so the Tab5 can
 * take it later; clusters are inflated with libzstd and liblzma, which
 * the CardputerZero's BSP and Raspberry Pi OS have.
 *
 * The rows are the file's front articles in title order: the
 * X/listing/titleOrdered/v1 listing that every libzim 7 file has (the
 * articles and their redirects, not the scripts, styles and images), or
 * for an older file, the title pointer list's article namespace ('A').
 * Both are read from the file a row at a time where they are stored
 * uncompressed, as Kiwix stores them: opening reads no more than the
 * header, a few directory entries and the title.
 *
 * Not reentrant: one call at a time on a zim_t, as stardict.c.
 *
 * Built with -DZIM_NO_LZMA (the Tab5's build), xz is left out and a file
 * that uses it is refused by zim_open(), with the reason.
 *
 * The format: https://wiki.openzim.org/wiki/ZIM_file_format
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct zim zim_t;

/* NULL on failure, with the reason in err. */
zim_t* zim_open(const char* path, char* err, size_t err_len);
void zim_close(zim_t* z);

/* M/Title, else the file's stem. */
const char* zim_name(const zim_t* z);
uint32_t zim_rows(const zim_t* z); /* articles and redirects, together */

/* Row r's title into buf (cut to fit, NUL terminated); whether it is a
 * redirect, and if so the title it leads to into to (if not NULL).
 * 0 on success, -1 on a read error. */
int zim_row(zim_t* z, uint32_t r, char* buf, size_t len, int* is_redirect, char* to, size_t to_len);

/* The first row whose title is at or after key, byte order as the file
 * sorts them; zim_rows() when there is none. */
uint32_t zim_lower_bound(zim_t* z, const char* key);

/* Row r's page (following redirects), malloc'd and NUL terminated, its
 * length in *len and its title in title; NULL on a read error. */
char* zim_row_page(zim_t* z, uint32_t r, size_t* len, char* title, size_t title_len);

/* A metadata value (M/<name>: Title, Language, Description, Date ...),
 * malloc'd and NUL terminated; NULL if absent. */
char* zim_metadata(zim_t* z, const char* name);

/* A Kiwix page reduced to text for a small screen: the article's body
 * (mw-parser-output) without scripts, styles, edit links, audio tables,
 * references or category links; headings and list items on lines of
 * their own, ordered lists numbered, table cells side by side, entities
 * decoded. malloc'd; NULL if out of memory. */
char* zim_html_text(const char* html, size_t len);

#ifdef __cplusplus
}
#endif
