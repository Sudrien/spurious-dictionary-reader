# SPDX-License-Identifier: MIT
# 0042: main/batttext.c, the battery's words in the header (Errant's test).
CFLAGS ?= -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all
CPPFLAGS += -I../../main

batttexttest: batttexttest.c ../../main/batttext.c ../../main/batttext.h
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ batttexttest.c ../../main/batttext.c

run: batttexttest
	./batttexttest

clean:
	rm -f batttexttest
.PHONY: run clean
