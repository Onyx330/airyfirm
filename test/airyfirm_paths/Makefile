CC ?= cc
CFLAGS ?= -std=gnu11 -Wall -Wextra -Werror

.PHONY: all run clean
all: test_paths test_rolling

test_paths: test_paths.c ../../src/record/airyfirm_paths.c
	$(CC) $(CFLAGS) $^ -o $@

test_rolling: test_rolling.c ../../src/record/rolling.c
	$(CC) $(CFLAGS) $^ -o $@

run: all
	./test_paths
	./test_rolling

clean:
	rm -f test_paths test_rolling
