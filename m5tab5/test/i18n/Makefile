# SPDX-License-Identifier: MIT
# 0031: main/i18n.c over the committed main/i18n_tab.c, inflated with
# main/inflate.c (i18ntest.c), and tools/i18n.py check: the YAML and the
# table agree with main/'s marked strings.
MAIN := ../../main
CFLAGS ?= -std=c11 -O1 -g -Wall -Wextra -Werror \
          -fsanitize=address,undefined -fno-sanitize-recover=all

all: run

i18ntest: i18ntest.c $(MAIN)/i18n.c $(MAIN)/i18n_tab.c $(MAIN)/inflate.c $(MAIN)/i18n.h
	$(CC) $(CFLAGS) -I$(MAIN) -o $@ i18ntest.c $(MAIN)/i18n.c $(MAIN)/i18n_tab.c $(MAIN)/inflate.c

run: i18ntest
	python3 -I ../../tools/i18n.py check
	./i18ntest

clean:
	rm -f i18ntest
.PHONY: all run clean
