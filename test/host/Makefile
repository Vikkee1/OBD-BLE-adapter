# Host-native unit tests for the hardware-independent logic in main/src.
# No ESP-IDF toolchain, no QEMU - just a plain host gcc. See the comment at
# the top of test_obd_diag.c for how obd_diag.c (which is full of `static`
# functions) gets tested from here.

CC      ?= gcc
ROOT    := $(abspath ../..)
CFLAGS  := -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare \
           -I$(ROOT)/main/include -I$(ROOT)/main/src -Istubs -I.
BUILD   := build

TESTS := $(BUILD)/test_obd_diag

.PHONY: test clean

test: $(TESTS)
	@set -e; for t in $(TESTS); do echo "--- $$t ---"; ./$$t; done

$(BUILD)/test_obd_diag: test_obd_diag.c fakes.c test_framework.h $(ROOT)/main/src/obd_diag.c $(ROOT)/main/include/obd_diag.h | $(BUILD)
	$(CC) $(CFLAGS) test_obd_diag.c fakes.c -o $@

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD)
