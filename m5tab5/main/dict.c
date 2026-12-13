/*
 * dict.c -- see dict.h.
 *
 * SPDX-License-Identifier: MIT
 */
#include "dict.h"

#include "stardict.h"
#include "zim.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* src: chosen. A ZIM title longer than this is cut (zim.c cuts at 511). */
#define TITLE_LEN 256

struct dict {
    sd_dict_t *sd;
    zim_t *zim;
    /* A ZIM's strings, which zim.c copies out rather than lends. */
    char word[TITLE_LEN];
    char head[TITLE_LEN];
    char defined[TITLE_LEN];
    /* The last row read, so the list's few rows are not read twice a
     * redraw (dict_row_word, then dict_row_is_syn). */
    uint32_t row;
    bool row_valid, row_redirect;
    char row_to[TITLE_LEN];
};

static bool is_zim_path(const char *path)
{
    size_t l = strlen(path);
    return l > 4 && !strcasecmp(path + l - 4, ".zim");
}

dict_t *dict_open(const char *path, char *err, size_t err_len)
{
    dict_t *d = calloc(1, sizeof *d);
    if (!d) {
        snprintf(err, err_len, "out of memory");
        return NULL;
    }
    if (is_zim_path(path))
        d->zim = zim_open(path, err, err_len);
    else
        d->sd = sd_open(path, err, err_len);
    if (!d->zim && !d->sd) {
        free(d);
        return NULL;
    }
    return d;
}

void dict_close(dict_t *d)
{
    if (!d) return;
    if (d->sd) sd_close(d->sd);
    if (d->zim) zim_close(d->zim);
    free(d);
}

bool dict_is_zim(dict_t *d) { return d->zim != NULL; }

const char *dict_name(dict_t *d)
{
    return d->zim ? zim_name(d->zim) : sd_name(d->sd);
}

uint32_t dict_rows(dict_t *d)
{
    return d->zim ? zim_rows(d->zim) : sd_rows(d->sd);
}

static bool zim_row_load(dict_t *d, uint32_t r)
{
    if (d->row_valid && d->row == r) return true;
    int redirect = 0;
    if (zim_row(d->zim, r, d->word, sizeof d->word, &redirect, d->row_to, sizeof d->row_to)) {
        d->row_valid = false;
        d->word[0] = 0;
        d->row_to[0] = 0;
        return false;
    }
    d->row = r;
    d->row_valid = true;
    d->row_redirect = redirect != 0;
    return true;
}

const char *dict_row_word(dict_t *d, uint32_t r)
{
    if (!d->zim) return sd_row_word(d->sd, r);
    zim_row_load(d, r);
    return d->word;
}

bool dict_row_is_syn(dict_t *d, uint32_t r)
{
    if (!d->zim) return sd_row_is_syn(d->sd, r);
    return zim_row_load(d, r) && d->row_redirect;
}

const char *dict_row_headword(dict_t *d, uint32_t r)
{
    if (!d->zim) return sd_word(d->sd, sd_row_entry(d->sd, r));
    zim_row_load(d, r);
    snprintf(d->head, sizeof d->head, "%s", d->row_to);
    return d->head;
}

static bool starts(dict_t *d, uint32_t r, const char *key)
{
    if (r >= zim_rows(d->zim) || !zim_row_load(d, r)) return false;
    return !strncmp(d->word, key, strlen(key));
}

uint32_t dict_lower_bound(dict_t *d, const char *key)
{
    if (!d->zim) return sd_lower_bound(d->sd, key);
    const uint32_t r = zim_lower_bound(d->zim, key);
    const unsigned char c = (unsigned char)key[0];
    if (!c || starts(d, r, key)) return r;
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return r;
    char other[TITLE_LEN];
    snprintf(other, sizeof other, "%s", key);
    other[0] = (char)(c ^ 0x20);
    const uint32_t o = zim_lower_bound(d->zim, other);
    return starts(d, o, other) ? o : r;
}

bool dict_can_sound_like(dict_t *d) { return d->sd != NULL; }

int dict_sounds_like(dict_t *d, const char *key, uint32_t *rows, int max,
                     void (*progress)(uint32_t done, uint32_t total))
{
    if (!d->sd) return 0;
    return sd_sounds_like(d->sd, key, rows, max, progress);
}

char *dict_define(dict_t *d, uint32_t r, const char **word)
{
    if (!d->zim) {
        const uint32_t entry = sd_row_entry(d->sd, r);
        *word = sd_word(d->sd, entry);
        return sd_define(d->sd, entry);
    }
    size_t len = 0;
    char *page = zim_row_page(d->zim, r, &len, d->defined, sizeof d->defined);
    if (!page) {
        snprintf(d->defined, sizeof d->defined, "%s", dict_row_word(d, r));
        *word = d->defined;
        return NULL;
    }
    *word = d->defined;
    char *text = zim_html_text(page, len);
    free(page);
    return text;
}

void dict_describe(dict_t *d, char *buf, size_t len)
{
    if (d->zim) {
        snprintf(buf, len, "%u entries", (unsigned)zim_rows(d->zim));
        return;
    }
    snprintf(buf, len, "%u words, %u synonyms%s", (unsigned)sd_count(d->sd),
             (unsigned)sd_syn_count(d->sd),
             sd_resorted(d->sd) ? " (out of order: sorted)" : "");
}
