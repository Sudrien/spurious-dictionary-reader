/*
 * dict.h -- a dictionary, StarDict (stardict.c) or ZIM (zim.c), as
 * main.c reads it: rows in order, a prefix search, a row's definition as
 * text. By the file's name: a .zim, else a StarDict .ifo. The
 * CardputerZero's dictionary_source.h is the same idea in C++.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct dict dict_t;

/* NULL on failure, the reason in err (stardict.c's or zim.c's, English). */
dict_t *dict_open(const char *path, char *err, size_t err_len);
void dict_close(dict_t *d);

const char *dict_name(dict_t *d);
uint32_t dict_rows(dict_t *d);
bool dict_is_zim(dict_t *d);

/* Row r's word; a synonym's (a ZIM's redirect's) own spelling. Valid
 * until the next dict_row_word() on d. */
const char *dict_row_word(dict_t *d, uint32_t r);
bool dict_row_is_syn(dict_t *d, uint32_t r);
/* Where a synonym leads. Valid until the next dict_row_headword(). */
const char *dict_row_headword(dict_t *d, uint32_t r);

/* The first row at or after key. A ZIM's titles are case-sensitive in
 * the file's byte order: when the key as typed starts no title, its first
 * letter in the other case is tried, as the CardputerZero does. */
uint32_t dict_lower_bound(dict_t *d, const char *key);

/* Sounds like: StarDict's only, for now. */
bool dict_can_sound_like(dict_t *d);
int dict_sounds_like(dict_t *d, const char *key, uint32_t *rows, int max,
                     void (*progress)(uint32_t done, uint32_t total));

/* Row r's definition as text, malloc'd; its headword in *word (valid
 * until the next dict_define()). NULL on a read error. */
char *dict_define(dict_t *d, uint32_t r, const char **word);

/* For the log: "54668 entries", "11234 words, 512 synonyms (out of order:
 * sorted)". */
void dict_describe(dict_t *d, char *buf, size_t len);
