# SPDX-License-Identifier: MIT
# The firmware's tests that need a C compiler and Python alone, under ASan and
# UBSan: `make -C m5tab5/test`. Both workflows run them. test/dict is not among
# them, as it wants openZIM's files: cardputerzero.yml runs it.
TESTS := batttext i18n kiwix scrollbar stardict

run: $(TESTS)

$(TESTS):
	$(MAKE) -C $@ run

clean:
	for t in $(TESTS); do $(MAKE) -C $$t clean; done
.PHONY: run clean $(TESTS)
