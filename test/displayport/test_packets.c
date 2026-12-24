/* AIRYFIRM: damaged, truncated and hostile OSD packets through the goggle's own
 * receiver (recive_one_frame -> parser_osd / parser_config), under ASan/UBSan.
 *
 * Rows: the packet's row field is 0..31, the grid has HD_VMAX (18). hdzero-vtx
 * sends rows 18 and 19 for a 53x20 canvas. */
#include "core/msp_displayport.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t time_s(void) { return 0; }
void osd_signal_update(void) {}
void load_fc_osd_font(uint8_t fhd) { (void)fhd; }

extern uint8_t crc8tab[256];
static uint32_t rng = 1;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

/* A framed packet with a correct CRC: the parser sees every payload. */
static int frame(uint8_t *out, uint8_t index, const uint8_t *data, int len) {
    int n = 0;
    out[n++] = HEADER0; out[n++] = HEADER1; out[n++] = index; out[n++] = (uint8_t)len;
    memcpy(out + n, data, (size_t)len); n += len;
    uint8_t c0 = 0, c1 = 0;
    for (int i = 0; i < n; i++) { c0 ^= out[i]; c1 = crc8tab[c1 ^ out[i]]; }
    out[n++] = c0; out[n++] = c1;
    return n;
}

static void test_every_row(void) {
    uint8_t p[80], d[64];
    for (int res = 0; res < 8; res++)
        for (int row = 0; row < 32; row++) {
            if (res == 7 && row == 31) continue;                /* 0xff is the configuration packet */
            memset(d, 0xff, sizeof(d));
            const int n = frame(p, (uint8_t)(res << 5 | row), d, 63);
            recive_one_frame(p, (uint8_t)n);
            recive_one_frame(p, (uint8_t)n);                    /* a resolution counts from the second */
        }
}

static void test_good_row(void) {
    uint8_t p[80], d[64] = {0};
    d[0] = 0x07;                                               /* HD 50x18, cells 0..2 */
    d[7] = 'A'; d[8] = 'B'; d[9] = 'C';
    const int n = frame(p, (uint8_t)(HD_5018 << 5 | 17), d, 11);
    recive_one_frame(p, (uint8_t)n);
    recive_one_frame(p, (uint8_t)n);
    assert(fc_osd[17][0] == 'A' && fc_osd[17][2] == 'C' && fc_osd[17][3] == ' ');
}

static void test_random(long packets) {
    uint8_t p[256], d[64];
    for (long k = 0; k < packets; k++) {
        for (int i = 0; i < 64; i++) d[i] = (uint8_t)rnd();
        int n = frame(p, rnd() % 5 ? (uint8_t)rnd() : 0xff, d, (int)(rnd() % 64));
        switch (rnd() % 5) {
        case 0: p[rnd() % (uint32_t)n] ^= (uint8_t)(1u << (rnd() & 7)); break;     /* a flipped bit */
        case 1: n = (int)(rnd() % (uint32_t)n) + 1; break;                         /* cut short */
        case 2: for (int i = 0; i < 40; i++) p[n++] = (uint8_t)rnd(); break;       /* noise after it */
        default: break;
        }
        for (int at = 0; at < n;) {                                                /* in UART-sized pieces */
            const int m = 1 + (int)(rnd() % 32), len = at + m > n ? n - at : m;
            recive_one_frame(p + at, (uint8_t)len);
            at += len;
        }
    }
}

int main(int argc, char **argv) {
    test_every_row();
    test_random(argc > 1 ? atol(argv[1]) : 300000);
    test_good_row();                                           /* still in step after all that */
    test_good_row();
    puts("DisplayPort packets: every row, random and damaged input stay in bounds: PASS");
    return 0;
}
