/* AIRYFIRM V4 phase 3: the Betaflight OSD reader. Fixtures are written the
 * way Betaflight 4.5.3 src/main/osd/osd_elements.c formats each element. */
#include "core/airy_fc_osd.h"
#include <assert.h>
static float fabs_(float x) { return x < 0 ? -x : x; }
#include <stdio.h>
#include <string.h>

enum { ROWS = 18, COLS = 50 };
static uint16_t grid[ROWS][COLS];

static void clear(void) {
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) grid[r][c] = ' ';
}
/* Text with \x escapes for symbols; codes 0x80+ through the second form. */
static void put(int r, int c, const char *s) {
    for (int k = 0; s[k] && c + k < COLS; k++) grid[r][c + k] = (uint8_t)s[k];
}
static void sym(int r, int c, uint16_t code) { grid[r][c] = code; }

static void parse(airy_fc_telem_t *t, const char *variant, uint64_t grid_at, uint64_t now) {
    airy_fc_osd_parse(&grid[0][0], ROWS, COLS, variant, grid_at, now, t);
}
static bool near(float a, float b) { return fabs_(a - b) < 0.01f; }

/* A full Betaflight screen, as osd_elements.c draws it. */
static void betaflight_screen(void) {
    clear();
    sym(0, 1, BF_SYM_BATT_FULL + 2); put(0, 2, "16.8"); sym(0, 6, BF_SYM_VOLT);      /* main battery */
    sym(1, 1, BF_SYM_BATT_FULL + 2); put(1, 2, "3.92"); sym(1, 6, BF_SYM_VOLT);      /* average cell */
    put(2, 1, " 12.40"); sym(2, 7, BF_SYM_AMP);                                       /* "%3u.%02u" */
    put(3, 1, "1250"); sym(3, 5, BF_SYM_MAH);                                         /* "%4d" */
    sym(0, 44, BF_SYM_RSSI); put(0, 45, "98");
    sym(1, 44, BF_SYM_LINK_QUALITY); put(1, 45, "2:99");                              /* CRSF */
    sym(8, 1, BF_SYM_ALTITUDE); put(8, 2, "42.0"); sym(8, 6, BF_SYM_M);
    sym(8, 44, BF_SYM_SPEED); put(8, 45, " 58"); sym(8, 48, BF_SYM_KPH);
    sym(17, 1, BF_SYM_SAT_L); sym(17, 2, BF_SYM_SAT_R); put(17, 3, "12");
    sym(0, 22, BF_SYM_FLY_M); put(0, 23, "05:23");
    put(16, 23, "ACRO");
    put(12, 21, "DISARMED");
    sym(16, 1, BF_SYM_THR); put(16, 2, " 42");
}

static void test_full_screen(void) {
    airy_fc_telem_t t;
    airy_fc_telem_reset(&t);
    betaflight_screen();
    parse(&t, "BTFL", 1000, 1500);
    assert(t.status == 0 && t.fresh);
    assert(t.pack_v.have && near(t.pack_v.value, 16.8f));
    assert(t.cell_v.have && near(t.cell_v.value, 3.92f));
    assert(t.amps.have && near(t.amps.value, 12.40f));
    assert(t.mah.have && near(t.mah.value, 1250));
    assert(t.rssi_pct.have && near(t.rssi_pct.value, 98));
    assert(t.lq_pct.have && near(t.lq_pct.value, 99));
    assert(t.alt_m.have && near(t.alt_m.value, 42.0f));
    assert(t.speed_kmh.have && near(t.speed_kmh.value, 58));
    assert(t.sats.have && near(t.sats.value, 12));
    assert(t.fly_s.have && near(t.fly_s.value, 5 * 60 + 23));
    assert(t.have_mode && !strcmp(t.mode, "ACRO"));
    assert(t.disarmed);
    assert(t.ambiguous == 0);
}

static void test_unsupported_and_stale(void) {
    airy_fc_telem_t t;
    airy_fc_telem_reset(&t);
    betaflight_screen();
    parse(&t, "INAV", 1000, 1500);                 /* another glyph set: nothing read */
    assert(t.status == AIRY_FC_UNSUPPORTED && !t.pack_v.have && !t.have_mode && !t.disarmed);
    parse(&t, NULL, 1000, 1500);
    assert(t.status == AIRY_FC_UNSUPPORTED);
    airy_fc_telem_reset(&t);
    parse(&t, "BTFL", 1000, 1500);
    assert(t.cell_v.have);
    /* The grid stops updating: readings are held, then dropped. */
    parse(&t, "BTFL", 1000, 1000 + AIRY_FC_FRESH_MS + 1);
    assert(!t.fresh && t.status == AIRY_FC_NO_GRID);
    parse(&t, "BTFL", 1000, 1500 + AIRY_FC_HOLD_MS + 1);
    assert(!t.cell_v.have && !t.amps.have && !t.have_mode && !t.disarmed);
    /* No grid at all. */
    airy_fc_telem_reset(&t);
    parse(&t, "BTFL", 0, 1500);
    assert(!t.fresh && !t.cell_v.have);
}

static void test_blink_hold(void) {
    airy_fc_telem_t t;
    airy_fc_telem_reset(&t);
    betaflight_screen();
    parse(&t, "BTFL", 10000, 10000);
    for (int c = 0; c < COLS; c++) grid[2][c] = ' ';          /* current blinked off */
    parse(&t, "BTFL", 10400, 10500);
    assert(t.amps.have && near(t.amps.value, 12.40f));        /* held */
    parse(&t, "BTFL", 11900, 12000);
    assert(!t.amps.have);                                     /* gone past the hold */
    assert(t.cell_v.have);                                    /* the rest still read */
}

static void test_ambiguous_and_garbage(void) {
    airy_fc_telem_t t;
    airy_fc_telem_reset(&t);
    clear();
    put(2, 1, " 12.40"); sym(2, 7, BF_SYM_AMP);
    put(5, 1, "  3.10"); sym(5, 7, BF_SYM_AMP);               /* two currents: which one? */
    parse(&t, "BTFL", 1000, 1000);
    assert(!t.amps.have && t.ambiguous == 1);
    clear();
    put(0, 1, "16.8V 12.4A RSSI 98 LQ 99 1250MAH");           /* plain text, no symbols */
    put(16, 23, "HORIZON");                                  /* not the HOR element */
    put(4, 10, "ARMED");                                      /* never read as an arm state */
    sym(8, 44, BF_SYM_SPEED); grid[8][45] = '-'; sym(8, 46, BF_SYM_KPH);   /* no GPS fix */
    sym(8, 1, BF_SYM_ALTITUDE); grid[8][2] = '-';                          /* no baro */
    sym(1, 1, BF_SYM_BATT_FULL); put(1, 2, "3.9"); sym(1, 5, BF_SYM_VOLT); /* not a BF format */
    sym(3, 1, BF_SYM_BATT_FULL); put(3, 2, "99.9"); sym(3, 6, BF_SYM_VOLT);
    sym(3, 20, BF_SYM_BATT_FULL); put(3, 21, "88.8"); sym(3, 25, BF_SYM_VOLT);
    parse(&t, "BTFL", 2000, 2000);
    assert(!t.cell_v.have && !t.pack_v.have && !t.amps.have && !t.rssi_pct.have && !t.lq_pct.have);
    assert(!t.mah.have && !t.speed_kmh.have && !t.alt_m.have && !t.have_mode && !t.disarmed);
}

static void test_variants(void) {
    airy_fc_telem_t t;
    airy_fc_telem_reset(&t);
    clear();
    sym(8, 1, BF_SYM_ALTITUDE); put(8, 2, "-13.5"); sym(8, 7, BF_SYM_FT);   /* imperial */
    sym(8, 44, BF_SYM_SPEED); put(8, 45, " 31"); sym(8, 48, BF_SYM_MPH);
    sym(1, 44, BF_SYM_LINK_QUALITY); put(1, 45, "7");                       /* 0-9 scale */
    sym(0, 1, BF_SYM_MAIN_BATT); put(0, 2, "7.40"); sym(0, 6, BF_SYM_VOLT); /* 2S, critical symbol */
    put(16, 23, "HOR ");
    put(13, 20, " LAND NOW");
    parse(&t, "BTFL", 3000, 3000);
    assert(t.alt_m.have && near(t.alt_m.value, -13.5f * 0.3048f));
    assert(t.speed_kmh.have && fabs_(t.speed_kmh.value - 31 * 1.609344f) < 0.01f);
    assert(t.lq_pct.have && near(t.lq_pct.value, 70));
    assert(t.pack_v.have && near(t.pack_v.value, 7.40f) && !t.cell_v.have);
    assert(t.have_mode && !strcmp(t.mode, "HOR"));
    assert(t.batt_alert == 2);
    /* A 1S pack reads as its own cell. */
    clear();
    sym(0, 1, BF_SYM_BATT_FULL + 1); put(0, 2, "4.12"); sym(0, 6, BF_SYM_VOLT);
    parse(&t, "BTFL", 4000, 4000);
    assert(t.cell_v.have && near(t.cell_v.value, 4.12f));
}

/* Phase 4: home distance, the VTX element's power, Betaflight's warnings. */
static void test_phase4(void) {
    airy_fc_telem_t t;
    airy_fc_telem_reset(&t);
    clear();
    sym(15, 1, BF_SYM_HOMEFLAG); put(15, 2, "120"); sym(15, 5, BF_SYM_M);
    put(17, 42, "R:1:25");
    put(10, 20, "FAIL SAFE");
    put(12, 21, "DISARMED");
    parse(&t, "BTFL", 1000, 1000);
    assert(t.dist_m.have && near(t.dist_m.value, 120));
    assert(t.have_vtx_pwr && !strcmp(t.vtx_pwr, "25mW") && !t.vtx_pit);
    assert(t.warn_level == 2 && !strcmp(t.warn, "FAILSAFE") && t.disarmed);
    /* km with decimals; a label that is not a number; pit mode. */
    clear();
    sym(15, 1, BF_SYM_HOMEFLAG); put(15, 2, "1.25"); sym(15, 6, BF_SYM_KM);
    put(17, 40, "F:4:MAX:P");
    put(10, 20, "RSSI LOW");
    parse(&t, "BTFL", 1200, 1200);
    assert(near(t.dist_m.value, 1250) && !strcmp(t.vtx_pwr, "MAX") && t.vtx_pit);
    assert(t.warn_level == 1 && !strcmp(t.warn, "RSSI LOW"));
    /* No fix ("<flag>-"), locked VTX ("-:-:-:L"), words inside other words. */
    clear();
    sym(15, 1, BF_SYM_HOMEFLAG); put(15, 2, "-");
    put(17, 40, "-:-:-:L");
    put(10, 20, "NOFAIL SAFETY");
    put(11, 1, "ACRO:12:AB");                             /* not a band letter: a word */
    parse(&t, "BTFL", 1300, 1300);                        /* held from the last grid */
    assert(t.dist_m.have && t.have_vtx_pwr && t.warn_level == 1);
    parse(&t, "BTFL", 4000, 4000);                        /* past the hold */
    assert(!t.dist_m.have && !t.have_vtx_pwr && !t.vtx_pit && t.warn_level == 0 && !t.warn[0]);
    /* Two different VTX elements: ambiguous, not used. */
    clear();
    put(17, 1, "R:1:25"); put(17, 40, "R:1:200");
    const uint32_t amb = t.ambiguous;
    parse(&t, "BTFL", 5000, 5000);
    assert(!t.have_vtx_pwr && t.ambiguous == amb + 1);
}

static void test_bounds(void) {
    airy_fc_telem_t t;
    airy_fc_telem_reset(&t);
    clear();
    /* Symbols at the very end of a row, numbers running into the edge. */
    sym(0, COLS - 1, BF_SYM_BATT_FULL);
    put(1, COLS - 4, "12.3");
    sym(2, COLS - 1, BF_SYM_RSSI);
    sym(3, COLS - 2, BF_SYM_LINK_QUALITY); put(3, COLS - 1, "9");
    sym(4, COLS - 3, BF_SYM_FLY_M); put(4, COLS - 2, "05");
    sym(5, 0, BF_SYM_AMP);
    sym(6, 0, BF_SYM_MAH);
    put(7, 0, "12345678901234567890"); sym(7, 20, BF_SYM_AMP);              /* absurdly long */
    parse(&t, "BTFL", 5000, 5000);
    assert(!t.pack_v.have && !t.rssi_pct.have && !t.fly_s.have && !t.amps.have && !t.mah.have);
    assert(t.lq_pct.have && near(t.lq_pct.value, 90));
    airy_fc_osd_parse(NULL, ROWS, COLS, "BTFL", 5000, 5000, &t);
    airy_fc_osd_parse(&grid[0][0], 0, 0, "BTFL", 5000, 5000, &t);
    airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", 5000, 5000, NULL);
}

/* Betaflight's own full screens keep its OSD visible: the stick menu
 * (cms.c: cleared, "-- MAIN --" or the quick menu, '>' cursor, values right
 * aligned), the post-flight statistics (osd.c osdRefreshStats: cleared,
 * "--- STATS ---", label : value, mAh with its symbol), the boot screen. The
 * flight screen, the 0.5 s "ARMED" and a blank grid are not. */
static void test_fc_screens(void) {
    airy_fc_telem_t t;
    airy_fc_telem_reset(&t);
    clear();
    put(3, 18, "-- MAIN --");
    put(4, 18, ">PROFILE");  put(5, 19, "FEATURES"); put(6, 19, "OSD");
    put(7, 19, "FC&FIRMWARE"); put(8, 19, "MISC");  put(9, 19, "SAVE/EXIT");
    parse(&t, "BTFL", 1000, 1000);
    assert(t.fc_screen);
    clear();
    put(2, 18, "QUICK MENU"); put(4, 18, ">VTX BAND"); put(4, 40, "R"); put(5, 19, "VTX CHAN"); put(5, 40, "1");
    parse(&t, "BTFL", 1100, 1100);
    assert(t.fc_screen && t.fc_screen_at == 1100);

    /* Back to the flight screen: Betaflight's OSD goes after the hold. */
    clear();
    betaflight_screen();
    parse(&t, "BTFL", 1200, 1200);
    assert(t.fc_screen);                       /* held */
    parse(&t, "BTFL", 2800, 2800);
    assert(!t.fc_screen);

    clear();
    put(4, 18, "--- STATS ---");
    put(6, 12, "MIN BATTERY"); put(6, 30, ":"); put(6, 32, "14.80"); sym(6, 37, BF_SYM_VOLT);
    put(7, 12, "USED MAH"); put(7, 30, ":"); put(7, 32, "1250"); sym(7, 36, BF_SYM_MAH);
    put(8, 12, "MAX ALTITUDE"); put(8, 30, ":"); put(8, 32, "42.0"); sym(8, 36, BF_SYM_M);
    parse(&t, "BTFL", 3000, 3000);
    assert(t.fc_screen);
    airy_fc_telem_reset(&t);

    clear();
    put(9, 22, "ARMED");
    parse(&t, "BTFL", 1000, 1000);
    assert(!t.fc_screen);
    clear();
    parse(&t, "BTFL", 1100, 1100);
    assert(!t.fc_screen);
    /* A stale grid is not a screen (and not live either). */
    put(3, 18, "-- MAIN --"); put(4, 18, ">PROFILE");
    parse(&t, "BTFL", 1000, 5000);
    assert(!t.fc_screen);
    /* Only Betaflight's. */
    parse(&t, "INAV", 6000, 6000);
    assert(!t.fc_screen);
    puts("fc screens (menu, stats, boot) keep Betaflight's OSD: PASS");
}

/* Two cell readings at once (a torn frame, an OSD being edited) are not a
 * cell and a pack: a pack is a whole number of cells, at least two. */
static void test_two_cells(void) {
    airy_fc_telem_t t;
    airy_fc_telem_reset(&t);
    clear();
    sym(1, 1, BF_SYM_BATT_FULL + 2); put(1, 2, "3.97"); sym(1, 6, BF_SYM_VOLT);
    sym(9, 1, BF_SYM_BATT_FULL + 2); put(9, 2, "3.98"); sym(9, 6, BF_SYM_VOLT);
    parse(&t, "BTFL", 1000, 1000);
    assert(!t.pack_v.have && !t.cell_v.have);
    /* 2S: 7.96 V and 3.98 V is a pair. */
    clear();
    sym(1, 1, BF_SYM_BATT_FULL + 2); put(1, 2, "7.96"); sym(1, 6, BF_SYM_VOLT);
    sym(9, 1, BF_SYM_BATT_FULL + 2); put(9, 2, "3.98"); sym(9, 6, BF_SYM_VOLT);
    parse(&t, "BTFL", 1100, 1100);
    assert(t.pack_v.have && near(t.pack_v.value, 7.96f) && t.cell_v.have && near(t.cell_v.value, 3.98f));
    puts("two cell readings are not a pack: PASS");
}

int main(void) {
    test_full_screen();
    test_unsupported_and_stale();
    test_blink_hold();
    test_ambiguous_and_garbage();
    test_variants();
    test_phase4();
    test_fc_screens();
    test_two_cells();
    test_bounds();
    puts("FC OSD reader (Betaflight 4.5.3 formats): PASS");
    return 0;
}
