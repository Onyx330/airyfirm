/* AIRYFIRM V4 phase 5: what the full Canopy may blank of Betaflight's OSD.
 * Texts: Betaflight 4.5.3 osd_warnings.c (renderOsdWarning) and
 * runtime_config.c (armingDisableFlagNames), every one of them. */
#include "core/airy_canopy_layout.h"
#include "core/airy_fc_mask.h"
#include "core/airy_fc_osd.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ROWS = 18, COLS = 50 };
static uint16_t grid[ROWS][COLS];
static uint8_t hide[ROWS][COLS];

static void clear(void) { for (int i = 0; i < ROWS * COLS; i++) (&grid[0][0])[i] = ' '; }
static void put(int r, int c, const char *s) { for (int k = 0; s[k] && c + k < COLS; k++) grid[r][c + k] = (uint8_t)s[k]; }
static void sym(int r, int c, uint16_t v) { grid[r][c] = v; }
static void flight(void) {
    clear();
    sym(0, 1, 0x92); put(0, 2, "16.8"); sym(0, 6, BF_SYM_VOLT);
    sym(1, 1, 0x92); put(1, 2, "3.92"); sym(1, 6, BF_SYM_VOLT);
    put(2, 1, " 12.40"); sym(2, 7, BF_SYM_AMP);
    put(3, 1, "1250"); sym(3, 5, BF_SYM_MAH);
    sym(0, 44, BF_SYM_RSSI); put(0, 45, "98");
    sym(8, 24, 0x72); sym(8, 25, 0x73); sym(8, 26, 0x74);      /* crosshair */
    sym(8, 44, BF_SYM_SPEED); put(8, 45, " 58"); sym(8, 48, BF_SYM_KPH);
    sym(0, 22, BF_SYM_FLY_M); put(0, 23, "05:23");
    put(16, 23, "ACRO"); put(17, 42, "R:1:25"); put(5, 44, "123W");
}
static void build(void) { airy_fc_mask_build(&grid[0][0], ROWS, COLS, &hide[0][0]); }
static bool hidden(int r, int c) { return airy_fc_cell_hidden(hide[r][c], grid[r][c], grid[r][c]); }
static int visible_cells(void) {
    int n = 0;
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) n += grid[r][c] != ' ' && !hidden(r, c);
    return n;
}
/* s stands at (r, c) and all of it is drawn. */
static bool shown(int r, int c, const char *s) {
    for (int k = 0; s[k]; k++) if (s[k] != ' ' && hidden(r, c + k)) { printf("hidden in \"%s\" at %d\n", s, k); return false; }
    return true;
}

static const char *const kWarnings[] = {
    " BEACON ON", "ARM IN 0.4", "FAIL SAFE", "> CRASH FLIP <", "CRASH FLIP SWITCH", "LAUNCH 45", "LAUNCH", "RSSI LOW",
    "RSSI DBM", "RSNR LOW", "LINK QUALITY", " LAND NOW", "CPU OVERLOAD", "RESCUE N/A", "RESCUE OFF", "HEADFREE",
    "CORE \x7a:  85\x0e", "  ESC1T34", "ESC 1R 2T", "ESC 3TC", "LOW BATTERY", "RCSMOOTHING", "OVER CAP",
    "BATTERY CONTINUE", "BATT < FULL", "  * * * *",
    /* arming disabled reasons */
    "NOGYRO", "FAILSAFE", "RXLOSS", "NOT_DISARMED", "BOXFAILSAFE", "RUNAWAY", "CRASH", "THROTTLE", "ANGLE", "BOOTGRACE",
    "NOPREARM", "LOAD", "CALIB", "CLI", "CMS", "BST", "MSP", "PARALYZE", "GPS", "RESCUE_SW", "DSHOT_TELEM", "REBOOT_REQD",
    "DSHOT_BBANG", "NO_ACC_CAL", "MOTOR_PROTO", "ARMSWITCH",
    /* the modes that are emergencies; arming; words no release has yet */
    "!FS!", "RESC", "ARMED", "SOMETHING NEW 42", "XY",
};
#define N(a) (int)(sizeof(a) / sizeof((a)[0]))

static void test_telemetry_is_blanked(void) {
    flight(); build();
    assert(visible_cells() == 0);                              /* only the Canopy is left */
    put(12, 21, "DISARMED"); put(17, 30, "F:4:MAX:P"); build();
    assert(visible_cells() == 0);
    put(17, 30, "-:-:-:L  "); build();
    assert(visible_cells() == 0);
    put(16, 23, "ANGL"); build(); assert(visible_cells() == 0);
}

static void test_every_message_stays(void) {
    for (int k = 0; k < N(kWarnings); k++)
        for (int page = 0; page < 2; page++) {                 /* page 1: a severity font */
            flight();
            put(10, 18, kWarnings[k]);
            if (page) for (int c = 18; c < COLS; c++) if (grid[10][c] >= 'A' && grid[10][c] <= 'Z') grid[10][c] += 0x100;
            build();
            assert(shown(10, 18, kWarnings[k]));
            assert(hidden(0, 1) && hidden(1, 2) && hidden(16, 23));      /* the telemetry still is blanked */
        }
    /* "NOT_DISARMED" is a reason, not the DISARMED element. */
    airy_fc_telem_t t; airy_fc_telem_reset(&t);
    flight(); put(10, 18, "NOT_DISARMED");
    airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", 1000, 1000, &t);
    assert(!t.disarmed);
}

static void test_any_word_anywhere(void) {
    srand(5);
    for (int it = 0; it < 200000; it++) {
        flight();
        char w[14]; const int n = 2 + rand() % 12;
        for (int i = 0; i < n; i++) w[i] = (char)('A' + rand() % 26);
        w[n] = 0;
        if (!strcmp(w, "AIR") || !strcmp(w, "HOR") || !strcmp(w, "ACRO") || !strcmp(w, "ANGL") || !strcmp(w, "HEAD") ||
            !strcmp(w, "ATRN") || !strcmp(w, "DISARMED")) continue;
        const int r = rand() % ROWS, c = rand() % (COLS - n + 1);
        put(r, c, w);
        if (c) grid[r][c - 1] = ' ';                           /* a text of its own, not part of an element */
        if (c + n < COLS) grid[r][c + n] = ' ';
        build();
        if (!shown(r, c, w)) {
            printf("row %d: ", r);
            for (int k = 0; k < COLS; k++) putchar(grid[r][k] > 0x20 && grid[r][k] < 0x60 ? grid[r][k] : grid[r][k] == ' ' ? ' ' : '#');
            putchar('\n'); fflush(stdout);
            assert(!"a word is blanked");
        }
    }
}

/* Between two Canopy refreshes: a letter the mask has not seen is drawn. */
static void test_new_message_at_once(void) {
    flight(); build();
    const uint16_t before = grid[2][3];
    assert(airy_fc_cell_hidden(hide[2][3], before, '7'));      /* the current's digit changes */
    assert(!airy_fc_cell_hidden(hide[2][3], before, 'F'));     /* a warning written over it */
    assert(!airy_fc_cell_hidden(hide[10][20], ' ', 'F'));      /* or over nothing */
    assert(!airy_fc_cell_hidden(hide[16][23], 'A', 'F'));
}

static void test_modes_that_differ(void) {
    flight(); put(4, 10, "ANGL"); build();                     /* ACRO is there too: not read, not blanked */
    assert(shown(4, 10, "ANGL") && shown(16, 23, "ACRO"));
}

/* The VTX repeats a dead FC's last rows: packets go on, the screen does not change. */
static void test_dead_fc(void) {
    airy_fc_telem_t t; airy_fc_telem_reset(&t);
    flight();
    uint64_t now = 1000;
    for (; now < 1000 + AIRY_FC_STILL_MS; now += 250) {
        airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", now, now, &t);
        assert(t.fresh && !t.still);
    }
    airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", now, now, &t);
    assert(t.fresh && t.still);
    put(0, 23, "05:24");                                       /* it lives after all */
    airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", now + 250, now + 250, &t);
    assert(!t.still);
}

/* Menu pages with words that are also modes, a statistics page, a title on a
 * screen that still has telemetry. */
static void test_own_screens(void) {
    static const char *const pages[][4] = {{"-- MISC --", " AIR MODE   ON", " HEAD", " BACK"},
                                           {"-- RATE --", ">ACRO TRAINER", " R:1:25", ""},
                                           {"--- STATS ---", "ANGL", "HOR", ""}};
    for (int k = 0; k < 3; k++) {
        airy_fc_telem_t t; airy_fc_telem_reset(&t);
        clear();
        for (int i = 0; i < 4; i++) put(4 + i, 16, pages[k][i]);
        airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", 1000, 1000, &t);
        assert(t.fc_screen && !t.have_mode && !t.have_vtx_pwr);
        sym(0, 1, 0x92); put(0, 2, "16.8"); sym(0, 6, BF_SYM_VOLT);
        airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", 1250, 1250, &t);
        assert(t.fc_screen && t.fc_screen_at == 1250);
    }
}

static void test_canopy_words(void) {
    static const struct { const char *bf, *word; } k[] = {
        {"RESCUE N/A", "RESCUE N/A"}, {"RESCUE OFF", "RESCUE OFF"}, {"HEADFREE", "HEADFREE"}, {"ESC1T34", "ESC WARN"},
        {"ESC 1R 2T", "ESC WARN"}, {"CORE \x7a:  85\x0e", "CORE HOT"}, {"RCSMOOTHING", "RC SMOOTHING"}};
    for (int i = 0; i < N(k); i++) {
        airy_fc_telem_t t; airy_fc_telem_reset(&t);
        flight(); put(10, 18, k[i].bf);
        airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", 1000, 1000, &t);
        assert(t.warn_level == 1 && !strcmp(t.warn, k[i].word));
    }
    static const char *const no[] = {"ESC RATE", "ESC1234", "RESC", "ESCAPE 1T", "CORE", "SCORE \x7a"};
    for (int i = 0; i < N(no); i++) {
        airy_fc_telem_t t; airy_fc_telem_reset(&t);
        flight(); put(10, 18, no[i]);
        airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", 1000, 1000, &t);
        assert(!t.warn_level);
    }
}

static void test_ratio(void) {
    assert(airy_canopy_layout_43(true, false, false) && airy_canopy_layout_43(true, true, false));
    assert(!airy_canopy_layout_43(false, false, true) && !airy_canopy_layout_43(false, true, false));
    assert(airy_canopy_layout_43(false, true, true));          /* 16:9 chosen, 4:3 picture: never in the bars */
}

/* --- craft / pilot names (airy_fc_label.h) ------------------------------- */
static airy_fc_labels_t names;
/* One screen every 250 ms for ms: text at row 6, optionally a warning at row 10. */
static uint64_t fly(uint64_t now, unsigned ms, const char *text, const char *warn, bool armed, bool blink, float *timer) {
    for (unsigned t = 0; t < ms; t += 250, now += 250) {
        flight();
        if (!blink || (t / 500) % 2) put(6, 18, text);
        if (warn) put(10, 20, warn);
        if (armed) *timer += 0.25f; else put(12, 21, "DISARMED");
        airy_fc_labels_update(&names, &grid[0][0], ROWS, COLS, !armed, (float)(int)*timer, now);
    }
    airy_fc_mask_build_named(&grid[0][0], ROWS, COLS, &names, &hide[0][0]);
    return now;
}
static void test_names(void) {
    float timer = 0; uint64_t now = 1000;
    memset(&names, 0, sizeof(names));
    /* Betaflight's own placeholders: names from the first frame. */
    fly(now, 250, "CRAFT_NAME", NULL, false, false, &timer); assert(!shown(6, 18, "CRAFT_NAME"));
    fly(now, 250, "PILOT_NAME", NULL, false, false, &timer); assert(!shown(6, 18, "PILOT_NAME"));
    fly(now, 250, "CRAFT_NAME X", NULL, false, false, &timer); assert(shown(6, 18, "CRAFT_NAME X"));
    /* A set name: on screen on the bench however long, blanked once it has stood through arming. */
    memset(&names, 0, sizeof(names)); now = 1000;
    now = fly(now, 120000, "MY QUAD 5", NULL, false, false, &timer); assert(shown(6, 18, "MY QUAD 5") && !names.dirty);
    now = fly(now, 3000, "MY QUAD 5", NULL, true, false, &timer); assert(!shown(6, 18, "MY QUAD 5") && names.dirty);
    /* The next flight knows it at once; another text there is shown at once. */
    char kept[512]; airy_fc_labels_save(&names, kept, sizeof(kept));
    memset(&names, 0, sizeof(names)); assert(airy_fc_labels_load(&names, kept)); now = 1000; timer = 0;
    now = fly(now, 500, "MY QUAD 5", NULL, false, false, &timer); assert(!shown(6, 18, "MY QUAD 5"));
    now = fly(now, 250, "MY QUAD 6", NULL, false, false, &timer); assert(shown(6, 18, "MY QUAD 6"));
    /* Beside a warning elsewhere it is another element: proven on the bench. */
    memset(&names, 0, sizeof(names)); now = 1000;
    now = fly(now, 11000, "WHOOP", "THROTTLE", false, false, &timer); assert(!shown(6, 18, "WHOOP") && shown(10, 20, "THROTTLE"));
    /* An unknown message: blinking, or appearing later, is never a name - not even through arming. */
    memset(&names, 0, sizeof(names)); now = 1000;
    now = fly(now, 30000, "SOMETHING NEW", NULL, false, true, &timer); now = fly(now, 30000, "SOMETHING NEW", NULL, true, true, &timer);
    put(6, 18, "SOMETHING NEW"); airy_fc_mask_build_named(&grid[0][0], ROWS, COLS, &names, &hide[0][0]); assert(shown(6, 18, "SOMETHING NEW"));
    memset(&names, 0, sizeof(names)); now = 1000;
    now = fly(now, 8000, "-", NULL, false, false, &timer); now = fly(now, 30000, "PROP DAMAGE", NULL, false, false, &timer);
    now = fly(now, 30000, "PROP DAMAGE", NULL, true, false, &timer); assert(shown(6, 18, "PROP DAMAGE"));
    /* Nothing Betaflight warns with can become a name, with all the evidence there is. */
    for (size_t k = 0; k < sizeof(kWarnings) / sizeof(kWarnings[0]); k++) {
        const char *w = kWarnings[k];
        if (!strcmp(w, "SOMETHING NEW 42") || !strcmp(w, "XY")) continue;   /* made-up texts of the older test */
        memset(&names, 0, sizeof(names)); now = 1000;
        now = fly(now, 15000, w, "FAIL SAFE", false, false, &timer); now = fly(now, 15000, w, "RXLOSS", true, false, &timer);
        for (int i = 0; i < AIRY_FC_LABELS; i++) assert(!names.item[i].proven);
        assert(!names.dirty);
    }
    /* A damaged or hostile setting: refused, and it can never name a warning. */
    static const char *const bad[] = {"6,18", "6,18,4", "6,18,41", "99,1,4142", "6,18,4142", "6,18,0102;", "x", ";", "-1,2,4142;",
        "6,18,4641494C2053414645;" /* FAIL SAFE */, "6,18,414141414141414141414141414141414141414141414141414141414141;"};
    for (size_t k = 0; k < sizeof(bad) / sizeof(bad[0]); k++) {
        memset(&names, 0, sizeof(names)); 
        if (airy_fc_labels_load(&names, bad[k])) { printf("accepted: %s\n", bad[k]); assert(strcmp(bad[k], "99,1,4142") && 0); }
        assert(!names.learned[0].len);
    }
    puts("names: craft and pilot names blanked, no warning ever PASS");
}

int main(void) {
    test_names();
    test_telemetry_is_blanked();
    test_every_message_stays();
    test_any_word_anywhere();
    test_new_message_at_once();
    test_modes_that_differ();
    test_dead_fc();
    test_own_screens();
    test_canopy_words();
    test_ratio();
    printf("FC OSD mask: telemetry blanked, %d Betaflight messages and any other word stay: PASS\n", N(kWarnings));
    return 0;
}
