# SPDX-License-Identifier: MIT
# A host build of src/dict/zim.c and zim_text.c, with the stdio sd_io.h
# m5tab5's test uses: needs libzstd-dev and liblzma-dev.
TAB5 := ../../../m5tab5
CFLAGS ?= -O2 -g -Wall -Wextra -fsanitize=address,undefined
CPPFLAGS += -I../../src/dict -I$(TAB5)/main

zimcheck: zimcheck.c ../../src/dict/zim.c ../../src/dict/zim_text.c ../../src/dict/sd_io_posix.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $^ -lzstd -llzma

clean:
	rm -f zimcheck
.PHONY: clean
