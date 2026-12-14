/*
 * ime.h -- the keyboard's conversion tables on the card (0044): kana to
 * kanji (Mozc's dictionary) and pinyin to hanzi (CC-CEDICT), feckless-libs
 * 9039's kbd_imefiles.h files, in IME_SUBDIR on the volume the reader
 * downloads to -- a folder every feckless app can share, beside the fonts'
 * /.feckless/fonts.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "kbd_imefiles.h"

#define IME_SUBDIR "/.feckless/ime"

/* The table a layout converts with (KBD_LAYOUT_JA, _ZH), or NULL. */
const kbd_ime_file_t *ime_for_layout(uint8_t layout);

/* Where it goes on the volume the reader downloads to; false if there is
 * none or it does not fit. */
bool ime_path(const kbd_ime_file_t *f, char *out, size_t cap);

/* On the card at its size (the sha256 was checked when it came). */
bool ime_ready(const kbd_ime_file_t *f);

/* Whether the file at path is f, byte for byte: its size and sha256. */
bool ime_file_ok(const char *path, const kbd_ime_file_t *f);

/* The keyboard's lookup (kbd_lookup_fn): ctx is the kbd_ime_file_t.
 * Keeps the file open until the card changes or the other table is asked. */
int ime_lookup(void *ctx, const char *key, char *out, size_t cap);
