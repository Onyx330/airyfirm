/* AIRYFIRM V4 stability: random Betaflight OSD grids, clocks and receiver
 * states through the whole Canopy path (reader -> binding -> renderer), for
 * crashes, hangs, out-of-bounds and undefined behaviour under ASan/UBSan.
 *
 *   fuzz_canopy [iterations] [seed] [render_every]
 *
 * Not a unit test: it asserts only the invariants that must always hold
 * (terminated strings, levels in 0..1, nothing invented without a grid). */
#include "core/airy_canopy_bind.h"
#include "core/airy_canopy_hud.h"
#include "core/airy_fc_osd.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ROWS 18
#define COLS 50

static uint64_t rng = 0x9E3779B97F4A7C15ull;
static uint32_t rnd(void) {
    rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
    return (uint32_t)(rng >> 16);
}
static uint32_t below(uint32_t n) { return n ? rnd() % n : 0; }

/* Cells biased to what the reader looks for: symbols, digits, separators,
 * the letters of its words, plus any 16-bit code. */
static uint16_t cell(void) {
    static const uint16_t syms[] = {BF_SYM_RSSI, BF_SYM_THR, BF_SYM_VOLT, BF_SYM_MAH, BF_SYM_M, BF_SYM_C,
        BF_SYM_FT, BF_SYM_HOMEFLAG, BF_SYM_SAT_L, BF_SYM_SAT_R, BF_SYM_SPEED, BF_SYM_LINK_QUALITY, BF_SYM_KM,
        BF_SYM_MILES, BF_SYM_ALTITUDE, 0x90, 0x93, BF_SYM_MAIN_BATT, BF_SYM_AMP, BF_SYM_FLY_M, BF_SYM_MPH, BF_SYM_KPH};
    static const char text[] = "0123456789.:- !<>*RABEFLPDMAXACROANGLHORFAILSEDISRMDLNOWBTYQUCKPV";
    switch (below(6)) {
    case 0: return syms[below(sizeof(syms) / sizeof(syms[0]))];
    case 1: case 2: return (uint16_t)text[below(sizeof(text) - 1)];
    case 3: return 0x20;
    case 4: return (uint16_t)below(0x200);
    default: return (uint16_t)rnd();
    }
}

static const char *const kPieces[] = {
    "\x92" "16.8" "\x06", "\x92" "3.92" "\x06", " 12.40" "\x9a", "1250" "\x07", "\x01" "98", "\x7b" "2:99",
    "\x7f" "42.0" "\x0c", "\x70" " 58" "\x9e", "\x1e\x1f" "12", "\x9c" "05:23", "ACRO", "ANGL", "!FS!",
    "DISARMED", "LOW BATTERY", " LAND NOW", "FAIL SAFE", "RXLOSS", "> CRASH FLIP <", "RSSI LOW",
    "BATT < FULL", "R:1:25", "F:8:MAX:P", "-:-:-:L", "\x11" "120" "\x0c", "\x11" "1.25" "\x7d",
    "\x92" "99999.99" "\x06", "\x9c" "99:99", "\x7b" "9", "\x11" "-",
};

static void grid_fill(uint16_t g[ROWS][COLS]) {
    const int mode = (int)below(4);
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) g[r][c] = mode == 0 ? cell() : 0x20;
    /* Real elements at random places, cut at the edge, overlapping. */
    const int n = mode == 0 ? 3 : (int)below(30);
    for (int k = 0; k < n; k++) {
        const char *p = kPieces[below(sizeof(kPieces) / sizeof(kPieces[0]))];
        const int r = (int)below(ROWS), c = (int)below(COLS);
        for (int i = 0; p[i] && c + i < COLS; i++) g[r][c + i] = (uint8_t)p[i];
        if (below(4) == 0) g[r][(c + (int)below(8)) % COLS] = cell();  /* one corrupted cell */
    }
}

static void check_terminated(const char *s, size_t n) { assert(memchr(s, 0, n) != NULL); }

static void check_panel(const airy_canopy_panel_t *p) {
    for (int i = 0; i < AIRY_CANOPY_FIGURES; i++) {
        check_terminated(p->figures[i].value, sizeof(p->figures[i].value));
        check_terminated(p->figures[i].unit, sizeof(p->figures[i].unit));
    }
    for (int i = 0; i < AIRY_CANOPY_TRACKS; i++) {
        check_terminated(p->tracks[i].label, sizeof(p->tracks[i].label));
        assert(p->tracks[i].level >= 0.0f && p->tracks[i].level <= 1.0f);
    }
    for (int i = 0; i < AIRY_CANOPY_ROWS; i++) {
        assert(p->rows[i].nparts <= AIRY_CANOPY_PARTS);
        for (int k = 0; k < p->rows[i].nparts; k++) check_terminated(p->rows[i].parts[k].text, 40);
    }
    check_terminated(p->state, sizeof(p->state));
}

static double ms_since(const struct timespec *a) {
    struct timespec b; clock_gettime(CLOCK_MONOTONIC, &b);
    return (b.tv_sec - a->tv_sec) * 1e3 + (b.tv_nsec - a->tv_nsec) / 1e6;
}

int main(int argc, char **argv) {
    const long iters = argc > 1 ? atol(argv[1]) : 200000;
    if (argc > 2) rng ^= (uint64_t)atoll(argv[2]) * 0x2545F4914F6CDD1Dull;
    const long render_every = argc > 3 ? atol(argv[3]) : 500;
    static uint16_t grid[ROWS][COLS];
    static airy_metrics_t m;
    airy_fc_telem_t fc;
    airy_fc_telem_reset(&fc);
    uint64_t now = 1000;
    long renders = 0, max_hits = 0;
    double parse_ms = 0, render_ms = 0, render_max = 0;
    static const char *const variants[] = {"BTFL", "INAV", "ARDU", "BTF", "", NULL};
    for (long it = 0; it < iters; it++) {
        grid_fill(grid);
        /* The clock: mostly forward in small steps; sometimes big jumps,
         * sometimes backwards (a reset monotonic source must not crash). */
        switch (below(20)) {
        case 0: now += 600000; break;
        case 1: now = now > 5000 ? now - below(5000) : now; break;
        default: now += 1 + below(300); break;
        }
        const uint64_t grid_at = below(10) == 0 ? 0 : now - below(below(5) == 0 ? 5000 : 300);
        const char *variant = variants[below(10) < 7 ? 0 : below(6)];
        struct timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0);
        airy_fc_osd_parse(&grid[0][0], ROWS, COLS, variant, grid_at, now, &fc);
        parse_ms += ms_since(&t0);
        if (!fc.fresh) assert(fc.status != 0);
        if (variant != variants[0]) assert(fc.status == AIRY_FC_UNSUPPORTED && !fc.cell_v.have);
        check_terminated(fc.mode, sizeof(fc.mode));
        check_terminated(fc.vtx_pwr, sizeof(fc.vtx_pwr));
        check_terminated(fc.warn, sizeof(fc.warn));

        airy_diag_snapshot_t s;
        memset(&s, 0, sizeof(s));
        s.source = (airy_diag_source_t)below(5);
        for (int i = 0; i < 2; i++) s.rx_valid[i] = below(2);
        for (int i = 0; i < 4; i++) s.rx_rssi[i] = (uint8_t)rnd();
        s.vlq = (int)below(12) - 2;
        s.llock = below(2);
        s.vtx_temp_raw = (uint8_t)rnd();
        snprintf(s.channel, sizeof(s.channel), below(2) ? "R%u" : "", 1 + below(8));
        s.channel_mhz = below(3) ? 5000 + (int)below(1000) : 0;
        s.bw_narrow = (int)below(3) - 1;
        s.cam_mode = (int)below(20) - 2;
        s.cam_reported = below(2);
        s.goggle_temp_decic = below(4) ? (int)below(2000) - 200 : AIRY_DIAG_TEMP_UNKNOWN;
        s.input_mv = (int)below(30000) - 1;
        s.rec_active = below(2);
        memcpy(m.fc, below(2) ? "BTFL" : "INAV", 5);
        airy_canopy_panel_t l, r;
        airy_canopy_bind(&s, below(8) ? &m : NULL, below(16) ? &fc : NULL, now, &l, &r);
        check_panel(&l);
        check_panel(&r);
        if (fc.ambiguous > (uint32_t)max_hits) max_hits = fc.ambiguous;

        if (render_every > 0 && it % render_every == 0) {
            for (int side = 0; side < 2; side++) {
                const bool left = side == 0;
                int x, y, w, h;
                airy_canopy_wing_region(1280, 720, left, 1.0f, &x, &y, &w, &h);
                airy_canopy_surface_t surf = {x, y, w, h, calloc((size_t)w * h, 4)};
                assert(surf.pixels);
                clock_gettime(CLOCK_MONOTONIC, &t0);
                airy_canopy_draw_panel(&surf, 1280, 720, 1.0f, left, left ? &l : &r, &airy_canopy_theme_airy);
                const double d = ms_since(&t0);
                render_ms += d; if (d > render_max) render_max = d;
                if (getenv("FUZZ_HASH")) {      /* differential runs: one hash per render */
                    uint64_t hsh = 1469598103934665603ull;
                    for (size_t q = 0; q < (size_t)w * h; q++) { hsh ^= surf.pixels[q]; hsh *= 1099511628211ull; }
                    printf("%016llx\n", (unsigned long long)hsh);
                }
                renders++;
                free(surf.pixels);
            }
        }
    }
    airy_canopy_hud_release();
    printf("fuzz_canopy: %ld grids, %ld wing renders, ambiguous=%ld\n", iters, renders, max_hits);
    printf("  parse avg %.4f ms; render avg %.2f ms, max %.2f ms\n", parse_ms / (iters ? iters : 1),
           renders ? render_ms / renders : 0, render_max);
    puts("fuzz_canopy: no crash, invariants held PASS");
    return 0;
}
