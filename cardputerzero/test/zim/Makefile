# SPDX-License-Identifier: MIT
# A host build of m5tab5/main/zim.c and zim_text.c, with the stdio sd_io.h
# m5tab5's test uses: needs libzstd-dev and liblzma-dev.
TAB5 := ../../../m5tab5
CFLAGS ?= -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all
CPPFLAGS += -I../../src/dict -I$(TAB5)/main

zimcheck: zimcheck.c $(TAB5)/main/zim.c $(TAB5)/main/zim_text.c ../../src/dict/sd_io_posix.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $^ -lzstd -llzma

# As the Tab5 builds it: m5tab5/components/zstd (prefixed, forced in as
# there) instead of the system's libzstd, and no xz.
ZSTD := $(TAB5)/components/zstd
zimcheck_tab5: zimcheck.c $(TAB5)/main/zim.c $(TAB5)/main/zim_text.c ../../src/dict/sd_io_posix.c $(ZSTD)/zstddeclib.c
	$(CC) $(CFLAGS) -I$(ZSTD) -include $(ZSTD)/zstd_prefix.h -DZIM_NO_LZMA $(CPPFLAGS) -o $@ $^

clean:
	rm -f zimcheck zimcheck_tab5
.PHONY: clean
