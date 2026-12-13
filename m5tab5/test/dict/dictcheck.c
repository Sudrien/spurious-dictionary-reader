/*
 * dictcheck -- main/dict.c on a host, as main.c drives it: open a
 * dictionary (StarDict .ifo or ZIM), describe it, search for a word,
 * list the rows from there as the screen does (a synonym with where it
 * leads), and read the first one's definition.
 *
 *   dictcheck <file.ifo|file.zim> <word>
 *
 * SPDX-License-Identifier: MIT
 */
#include "dict.h"
#include "stardict.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: dictcheck <file.ifo|file.zim> <word>\n");
        return 2;
    }
    char err[200];
    dict_t *d = dict_open(argv[1], err, sizeof err);
    if (!d) {
        printf("refused: %s\n", err);
        return 1;
    }
    char what[96];
    dict_describe(d, what, sizeof what);
    printf("%s: %s; sounds like: %s\n", dict_name(d), what, dict_can_sound_like(d) ? "yes" : "no");
    const uint32_t r = dict_lower_bound(d, argv[2]);
    printf("lower_bound(%s) = %u of %u\n", argv[2], (unsigned)r, (unsigned)dict_rows(d));
    for (uint32_t i = r; i < r + 5 && i < dict_rows(d); i++) {
        const char *w = dict_row_word(d, i);
        const int hit = sd_has_prefix(w, argv[2]);
        if (dict_row_is_syn(d, i))
            printf("  %s%s (%s)\n", hit ? "*" : " ", dict_row_word(d, i), dict_row_headword(d, i));
        else
            printf("  %s%s\n", hit ? "*" : " ", w);
    }
    if (dict_can_sound_like(d)) {
        uint32_t hits[8];
        const int n = dict_sounds_like(d, argv[2], hits, 8, NULL);
        printf("sounds like %s:", argv[2]);
        for (int i = 0; i < n; i++) printf(" %s", dict_row_word(d, hits[i]));
        printf("\n");
    }
    if (r < dict_rows(d)) {
        const char *word;
        char *text = dict_define(d, r, &word);
        printf("---- %s\n%.400s%s\n----\n", word, text ? text : "(could not be read)",
               text && strlen(text) > 400 ? "..." : "");
        free(text);
    }
    dict_close(d);
    return 0;
}
