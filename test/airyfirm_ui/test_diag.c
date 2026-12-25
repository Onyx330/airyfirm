/* AIRYFIRM Live Diagnostics: sensor values and placement (host test).
 * All telemetry here is MOCK data, not hardware measurements. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "core/airy_diag.h"

/* AF-03: the NCT75 driver's read-error result is not a temperature. */
static void test_sensor(void) {
    assert(airy_diag_goggle_temp(AIRY_DIAG_SENSOR_READ_ERROR) == AIRY_DIAG_TEMP_UNKNOWN);
    assert(airy_diag_goggle_temp(-401) == AIRY_DIAG_TEMP_UNKNOWN);
    assert(airy_diag_goggle_temp(1501) == AIRY_DIAG_TEMP_UNKNOWN);
    assert(airy_diag_goggle_temp(0) == 0);
    assert(airy_diag_goggle_temp(415) == 415);
    assert(airy_diag_goggle_temp(-5) == -5);
    airy_diag_snapshot_t s;
    airy_diag_snapshot_init(&s);
    assert(s.goggle_temp_decic == AIRY_DIAG_TEMP_UNKNOWN && s.vlq == -1 && s.input_mv == -1 && !s.rec_active);
}

static void test_origin(void) {
    const int screens[][2] = {{1280, 720}, {1920, 1080}};
    const int boxes[][2] = {{300, 30}, {420, 180}, {600, 260}};
    for (int sc = 0; sc < 2; sc++)
        for (int b = 0; b < 3; b++)
            for (int p = 0; p < AIRY_DIAG_POS_COUNT; p++)
                for (int a = 0; a < 2; a++) {
                    int W = screens[sc][0], H = screens[sc][1], w = boxes[b][0], h = boxes[b][1];
                    int x, y;
                    airy_diag_origin(p, W, H, a, w, h, &x, &y);
                    assert(x >= 4 && y >= 4 && x + w <= W - 4 && y + h <= H - 4);
                    /* Corner placement keeps the screen centre clear. */
                    int cx = W / 2, cy = H / 2;
                    assert(!(x <= cx && cx <= x + w && y <= cy && cy <= y + h));
                    if (a) { /* inside the 4:3 picture area */
                        int left = (W - H * 4 / 3) / 2;
                        assert(x >= left && x + w <= left + H * 4 / 3);
                    }
                    if (p == AIRY_DIAG_POS_TOP_LEFT || p == AIRY_DIAG_POS_TOP_RIGHT)
                        assert(y == AIRY_DIAG_MARGIN_TOP);
                }
    /* Oversized box is clamped onto the screen. */
    int x, y;
    airy_diag_origin(AIRY_DIAG_POS_BOTTOM_RIGHT, 1280, 720, false, 2000, 900, &x, &y);
    assert(x == 4 && y == 4);
}

/* AIRYFIRM V0.6.1 regression (AF-04): the V0.6 panel was always drawn at a
 * fixed corner over the FC OSD. The grid below is the emulator's mock
 * Betaflight layout (osd.c osd_inject_mock_fc), in the HD layer geometry of
 * fc_osd_init(): 24x36 glyph cells starting at (20, 40). */
#define GR 18
#define GC 50
static uint16_t fc[GR * GC];

static void put(int r, int c, const char *t) {
    for (int k = 0; t[k] && c + k < GC; k++)
        fc[r * GC + c + k] = (uint8_t)t[k];
}

static void mock_betaflight(void) {
    for (int i = 0; i < GR * GC; i++)
        fc[i] = 0x20;
    put(0, 1, "16.8V");
    put(0, 22, "05:23");
    put(0, 43, "RSSI 98");
    put(1, 1, "12.4A");
    put(1, 45, "LQ 99");
    put(8, 1, "ALT  42M");
    put(8, 24, "-+-");
    put(8, 44, "58 KMH");
    put(16, 1, "THR  42%");
    put(16, 23, "ACRO");
    put(16, 42, "1250MAH");
    put(17, 1, "GPS 12");
    put(17, 20, "HOME  128M");
    put(17, 46, "REC");
}

static void test_fc_overlap_avoidance(void) {
    airy_fc_grid_t g = {fc, GR, GC, 24, 36, 20, 40};
    const int W = 1280, H = 720;
    int x, y;

    /* Overlap counting: cell (0,1) = '1' of 16.8V spans x 44..67, y 40..75. */
    mock_betaflight();
    assert(airy_diag_fc_overlap(&g, 44, 40, 24, 36) == 1);
    assert(airy_diag_fc_overlap(&g, 44, 40, 5 * 24, 36) == 5);   /* "16.8V" */
    assert(airy_diag_fc_overlap(&g, 600, 300, 10, 10) == 0);     /* empty cell */
    assert(airy_diag_fc_overlap(&g, 0, 0, 20, 40) == 0);         /* left of / above grid */
    assert(airy_diag_fc_overlap(NULL, 44, 40, 24, 36) == 0);
    assert(airy_diag_fc_overlap(&g, 44, 40, 0, 36) == 0);

    /* No FC OSD: the user's corner, unchanged from V0.6. */
    for (int i = 0; i < GR * GC; i++)
        fc[i] = 0x20;
    for (int p = 0; p < AIRY_DIAG_POS_COUNT; p++) {
        int ox, oy;
        airy_diag_origin(p, W, H, false, 260, 183, &ox, &oy);
        assert(airy_diag_place(p, W, H, false, 260, 183, &g, false, 0, 0, &x, &y) == AIRY_PLACE_PREFERRED);
        assert(x == ox && y == oy);
    }
    /* 0x00 (cleared at boot) also counts as empty. */
    for (int i = 0; i < GR * GC; i++)
        fc[i] = 0x00;
    assert(airy_diag_place(AIRY_DIAG_POS_TOP_RIGHT, W, H, false, 260, 183, &g, false, 0, 0, &x, &y) == AIRY_PLACE_PREFERRED);

    /* Mock Betaflight: every corner/size/aspect either finds a spot free of
     * FC glyphs outside the centre keep-out, or reports NONE. */
    mock_betaflight();
    const int boxes[][2] = {{260, 31}, {260, 88}, {280, 183}}; /* compact, standard, advanced (HD) */
    int moved = 0, none = 0;
    for (int a = 0; a < 2; a++)
        for (int b = 0; b < 3; b++)
            for (int p = 0; p < AIRY_DIAG_POS_COUNT; p++) {
                const int w = boxes[b][0], h = boxes[b][1];
                airy_place_t r = airy_diag_place(p, W, H, a, w, h, &g, false, 0, 0, &x, &y);
                if (r == AIRY_PLACE_NONE) {
                    none++;
                    continue;
                }
                moved += r == AIRY_PLACE_MOVED;
                assert(airy_diag_fc_overlap(&g, x, y, w, h) == 0);
                assert(x >= 4 && y >= 4 && x + w <= W - 4 && y + h <= H - 4);
                /* A moved panel never enters the centre keep-out (the user's
                 * own corner keeps the V0.6 geometry, see test_origin). */
                int in = a ? (W - H * 4 / 3) / 2 : 0;      /* where the picture begins */
                int kx0 = in + (W - 2 * in) * AIRY_DIAG_KEEPOUT_PCT / 100, ky0 = H * AIRY_DIAG_KEEPOUT_PCT / 100;
                if (r == AIRY_PLACE_MOVED)
                    assert(!(x < W - kx0 && x + w > kx0 && y < H - ky0 && y + h > ky0));
                if (a) {
                    int left = (W - H * 4 / 3) / 2;
                    assert(x >= left && x + w <= left + H * 4 / 3);
                }
            }
    printf("placement on mock Betaflight OSD: %d moved, %d without a free spot of 24\n", moved, none);
    assert(moved > 0);
    /* Compact always fits next to this layout. */
    for (int a = 0; a < 2; a++)
        for (int p = 0; p < AIRY_DIAG_POS_COUNT; p++)
            assert(airy_diag_place(p, W, H, a, 260, 31, &g, false, 0, 0, &x, &y) != AIRY_PLACE_NONE);
    /* Beside the Canopy: from a bottom corner the panel goes up along its own
     * side, above the wing, not into the middle between the wings. */
    for (int i = 0; i < GR * GC; i++)
        fc[i] = 0x20;
    for (int row = 13; row < GR; row++)
        for (int col = 0; col < GC; col++) {
            const int cx = g.off_x + col * g.cell_w;
            if ((cx + g.cell_w > 160 && cx < 420) || (cx + g.cell_w > 866 && cx < 1120)) fc[row * GC + col] = '#';
        }
    for (int h = 94; h <= 227; h += 133) {
        assert(airy_diag_place(AIRY_DIAG_POS_BOTTOM_LEFT, W, H, true, 254, h, &g, false, 0, 0, &x, &y) == AIRY_PLACE_MOVED);
        assert(x + 127 < 420 && y + h <= 535);
        assert(airy_diag_place(AIRY_DIAG_POS_BOTTOM_RIGHT, W, H, true, 254, h, &g, false, 0, 0, &x, &y) == AIRY_PLACE_MOVED);
        assert(x + 127 > 860 && y + h <= 535);
    }
    mock_betaflight();
    /* The exact V0.6 overlaps (Top R over RSSI/LQ, Bottom R over 1250MAH/REC). */
    int ox, oy;
    airy_diag_origin(AIRY_DIAG_POS_BOTTOM_RIGHT, W, H, false, 260, 88, &ox, &oy);
    assert(airy_diag_fc_overlap(&g, ox, oy, 260, 88) > 0);
    assert(airy_diag_place(AIRY_DIAG_POS_BOTTOM_RIGHT, W, H, false, 260, 88, &g, false, 0, 0, &x, &y) == AIRY_PLACE_MOVED);
    assert(airy_diag_fc_overlap(&g, x, y, 260, 88) == 0);

    /* Stability: a still-free current spot is kept (no jumping). */
    int sx = x, sy = y;
    int x2, y2;
    assert(airy_diag_place(AIRY_DIAG_POS_BOTTOM_RIGHT, W, H, false, 260, 88, &g, true, sx, sy, &x2, &y2) == AIRY_PLACE_MOVED);
    assert(x2 == sx && y2 == sy);
    /* ...but it returns to the user's corner as soon as that is free. */
    for (int i = 0; i < GR * GC; i++)
        fc[i] = 0x20;
    assert(airy_diag_place(AIRY_DIAG_POS_BOTTOM_RIGHT, W, H, false, 260, 88, &g, true, sx, sy, &x2, &y2) == AIRY_PLACE_PREFERRED);
    assert(x2 == ox && y2 == oy);

    /* Full screen of FC text: nothing is free -> NONE, origin returned. */
    for (int i = 0; i < GR * GC; i++)
        fc[i] = 'X';
    assert(airy_diag_place(AIRY_DIAG_POS_TOP_LEFT, W, H, false, 260, 31, &g, false, 0, 0, &x, &y) == AIRY_PLACE_NONE);
    airy_diag_origin(AIRY_DIAG_POS_TOP_LEFT, W, H, false, 260, 31, &ox, &oy);
    assert(x == ox && y == oy);

    /* FHD layer geometry (BoxPro: 36x54 cells from (20, 40)). */
    mock_betaflight();
    airy_fc_grid_t gf = {fc, GR, GC, 36, 54, 20, 40};
    airy_place_t r = airy_diag_place(AIRY_DIAG_POS_TOP_RIGHT, 1920, 1080, false, 390, 46, &gf, false, 0, 0, &x, &y);
    assert(r != AIRY_PLACE_NONE && airy_diag_fc_overlap(&gf, x, y, 390, 46) == 0);
}

static void test_refresh_gate(void) {
    uint32_t last = 0;
    for (uint32_t t = 0; t < 10000; t += 10)
        assert(!airy_diag_due(false, t, &last)); /* Off: never samples */
    assert(last == 0);
    int fires = 0;
    for (uint32_t t = 1000; t < 3000; t += 10)
        fires += airy_diag_due(true, t, &last);
    assert(fires == 8); /* 2 s at 250 ms */
    /* tick wrap-around */
    last = 0xFFFFFF00u;
    assert(!airy_diag_due(true, 0xFFFFFF10u, &last));
    assert(airy_diag_due(true, 0x00000100u, &last));
    assert(!airy_diag_due(true, 5, NULL));
}

int main(void) {
    test_sensor();
    test_origin();
    test_fc_overlap_avoidance();
    test_refresh_gate();
    puts("test_diag: all checks passed");
    return 0;
}
