# SPDX-License-Identifier: MIT
# 0038: main/kiwix.c, the library feed, on a host under ASan and UBSan.
CFLAGS ?= -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all
CPPFLAGS += -I../../main

kiwixcheck: kiwixcheck.c ../../main/kiwix.c ../../main/kiwix.h
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ kiwixcheck.c ../../main/kiwix.c

run: kiwixcheck
	./kiwixcheck feed.xml

clean:
	rm -f kiwixcheck
.PHONY: run clean
