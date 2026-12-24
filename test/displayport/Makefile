CC ?= cc
CFLAGS ?= -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined
CFLAGS += -Wno-unused-parameter -Wno-unused-variable -Wno-sign-compare -ffunction-sections -fdata-sections
CPPFLAGS += -DHDZBOXPRO=1 -D_DEFAULT_SOURCE -I../../src -I../../src/core -I../../lib/lvgl -I../../lib/log/include -I../../lib/minIni/src
LDFLAGS += -Wl,--gc-sections

.PHONY: all run clean
all: test_packets
test_packets: test_packets.c ../../src/core/msp_displayport.c ../../src/core/airy_metrics.c ../../lib/log/src/log.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDFLAGS) -pthread -o $@
run: test_packets
	./test_packets
clean:
	rm -f test_packets
