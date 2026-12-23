# SPDX-License-Identifier: MIT
# A host build of main/dict.c over everything beneath it, as the Tab5
# builds it: stardict.c and dmeta.c with the vendored inflater, zim.c and
# zim_text.c with the vendored zstd decoder (its prefix forced in, as
# components/zstd does) and no xz -- stdio in place of sd_io_fatfs.c.
TINFL := ../../components/tinfl
ZSTD := ../../components/zstd
CFLAGS ?= -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all
CPPFLAGS += -I../../main -I$(TINFL) -I$(ZSTD) -include $(ZSTD)/zstd_prefix.h -DZIM_NO_LZMA

dictcheck: dictcheck.c ../../main/dict.c ../../main/stardict.c ../../main/dmeta.c \
           ../../main/zim.c ../../main/zim_text.c ../stardict/sd_io_stdio.c \
           $(TINFL)/miniz_tinfl.c $(ZSTD)/zstddeclib.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $^

clean:
	rm -f dictcheck
.PHONY: clean
