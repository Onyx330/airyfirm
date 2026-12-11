CC ?= cc
CFLAGS ?= -std=gnu11 -Wall -Wextra -Werror

.PHONY: all run clean
all: test_fpga test_lifecycle

test_fpga: test_fpga.c ../../src/driver/airyfirm_fpga_osd.c
	$(CC) $(CFLAGS) $^ -o $@

test_lifecycle: test_lifecycle.c ../../src/core/airyfirm_clean_lifecycle.c
	$(CC) $(CFLAGS) $^ -o $@

run: all
	./test_fpga
	./test_lifecycle

clean:
	rm -f test_fpga test_lifecycle
