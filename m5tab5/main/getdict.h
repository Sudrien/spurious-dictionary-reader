/*
 * getdict.h -- dictionaries downloaded on the Tab5, from Kiwix's library
 * (0038): Wi-Fi typed on the screen (feckless_netform), the library's
 * Wiktionary and Wikipedia files listed and filtered, one downloaded
 * with feckless_fetch into dict/ on the card, resumably.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

/* The network's policy, once, from app_main(): the radio only while the
 * download screens are open, and no NTP. The network itself is the
 * launcher's -- standalone.c's for the .bin. */
void getdict_net_init(void);

/* The download screens, until Back. True with the finished file's path
 * in `path` when the person asked to open what they downloaded. */
bool getdict_run(char *path, size_t path_size);
