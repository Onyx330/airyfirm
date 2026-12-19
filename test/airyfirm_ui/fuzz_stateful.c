/* AIRYFIRM V4 stability, round 2: a Betaflight OSD that lives over time.
 *
 *   fuzz_stateful [frames] [seed] [glitch 0|1]
 *
 * One realistic screen (the elements the Canopy reads) evolves frame by
 * frame: values drift, elements blink and move, the UART tears rows (a frame
 * mixes the previous one's rows), the grid freezes, the FC reboots (blank
 * grid), the camera stops reporting its variant. Each frame goes through the
 * reader and the binding, and these must hold:
 *
 *  - deterministic: the same frame, clock and state give the same result;
 *  - holds expire: nothing reported is older than AIRY_FC_HOLD_MS;
 *  - finite numbers only;
 *  - nothing invented (glitch 0): every value reported was on the screen in
 *    the last few seconds;
 *  - nothing missed (glitch 0): on a clean, fresh frame each shown element
 *    is read as exactly what it shows.
 *
 * glitch 1 adds corrupted cells and a clock that can step backwards; the
 * value checks are then off (a corrupted digit is a different number), the
 * other invariants stay. */
#include "core/airy_canopy_bind.h"
#include "core/airy_fc_osd.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROWS 18
#define COLS 50
#define WINDOW_MS (AIRY_FC_FRESH_MS + AIRY_FC_HOLD_MS + 500)

static uint64_t rng = 0x9E3779B97F4A7C15ull;
static uint32_t rnd(void) {
    rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
    return (uint32_t)(rng >> 16);
}
static uint32_t below(uint32_t n) { return n ? rnd() % n : 0; }
static float frand(float lo, float hi) { return lo + (hi - lo) * (float)(rnd() & 0xFFFF) / 65535.0f; }

enum { E_PACK, E_CELL, E_AMPS, E_MAH, E_RSSI, E_LQ, E_ALT, E_SPD, E_SATS, E_FLY, E_DIST, E_MODE, E_VTX, E_WARN, E_BATT, E_N };
static const char *const kName[E_N] = {"pack", "cell", "amps", "mah", "rssi", "lq", "alt", "speed", "sats", "fly",
                                       "dist", "mode", "vtx", "warn", "batt"};

/* What a frame shows: numbers, and the texts (mode, power label, warning word). */
typedef struct { float v[E_N]; char text[E_N][16]; bool shown[E_N]; } truth_t;

#define HIST 1024
typedef struct { uint64_t t; float v; char s[16]; } hist_t;
static hist_t hist[E_N][HIST];
static int hist_n[E_N];

static void remember(int e, uint64_t t, float v, const char *s) {
    hist_t *h = &hist[e][hist_n[e]++ % HIST];
    h->t = t; h->v = v;
    snprintf(h->s, sizeof(h->s), "%s", s ? s : "");
}

static bool seen(int e, uint64_t now, float v, const char *s, float tol) {
    const int n = hist_n[e] < HIST ? hist_n[e] : HIST;
    for (int i = 0; i < n; i++) {
        const hist_t *h = &hist[e][i];
        if (h->t + WINDOW_MS < now) continue;
        if (s ? strcmp(h->s, s) == 0 : fabsf(h->v - v) <= tol) return true;
    }
    return false;
}

static uint16_t grid[ROWS][COLS], prev[ROWS][COLS], shown_grid[ROWS][COLS];
static int pos_r[E_N], pos_c[E_N];

static void layout(void) {
    int rows[ROWS];
    for (int i = 0; i < ROWS; i++) rows[i] = i;
    for (int i = ROWS - 1; i > 0; i--) { const int j = (int)below((uint32_t)i + 1), t = rows[i]; rows[i] = rows[j]; rows[j] = t; }
    for (int e = 0; e < E_N; e++) { pos_r[e] = rows[e]; pos_c[e] = (int)below(COLS - 16); }
}

static void put(int r, int c, const char *s) {
    for (int i = 0; s[i] && c + i < COLS; i++) grid[r][c + i] = (uint8_t)s[i];
}

static const char *const kModes[] = {"ACRO", "ANGL", "HOR", "AIR", "!FS!", "RESC", "HEAD", "ATRN"};
/* batt: the flight pack's own warnings (fc.batt_alert), not fc.warn. */
static const struct { const char *bf, *word; int batt; } kWarn[] = {
    {"FAIL SAFE", "FAILSAFE", 0}, {"RXLOSS", "RX LOSS", 0}, {"CRASH FLIP", "CRASH FLIP", 0}, {"RSSI LOW", "RSSI LOW", 0},
    {"LINK QUALITY", "RC LINK LOW", 0}, {"CPU OVERLOAD", "CPU OVERLOAD", 0}, {"BATT < FULL", "BATT NOT FULL", 0},
    {"LOW BATTERY", "", 1}, {" LAND NOW", "", 2},
};
#define NWARN (int)(sizeof(kWarn) / sizeof(kWarn[0]))
static int warn_batt(const char *bf) {
    for (int k = 0; k < NWARN; k++) if (!strcmp(kWarn[k].bf, bf)) return kWarn[k].batt;
    return 0;
}
static const char *const kPwr[] = {"25", "200", "400", "MAX", "1W"};

/* Betaflight keeps voltages in whole centivolts: the pack shows one decimal
 * from 1000 cV (10.0 V), two below; the cell always two. */
static void volt_text(int e, float v, char *b, size_t n) {
    const int cv = (int)(v * 100.0f);
    if (e == E_PACK && cv >= 1000) snprintf(b, n, "%d.%d", cv / 100, (cv % 100) / 10);
    else snprintf(b, n, "%d.%02d", cv / 100, cv % 100);
}

/* The screen as Betaflight 4.5 formats it. */
static void render(const truth_t *t) {
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) grid[r][c] = 0x20;
    char b[40];
    for (int e = 0; e < E_N; e++) {
        if (!t->shown[e]) continue;
        const int r = pos_r[e], c = pos_c[e];
        const float v = t->v[e];
        switch (e) {
        case E_PACK: case E_CELL:
            grid[r][c] = BF_SYM_BATT_FULL + (uint16_t)below(8);
            volt_text(e, v, b, sizeof(b)); put(r, c + 1, b);
            grid[r][c + 1 + strlen(b)] = BF_SYM_VOLT; break;
        case E_AMPS: snprintf(b, sizeof(b), "%3d.%02d", (int)(v * 100) / 100, (int)(v * 100) % 100); put(r, c, b);
            grid[r][c + strlen(b)] = BF_SYM_AMP; break;
        case E_MAH: snprintf(b, sizeof(b), "%4d", (int)v); put(r, c, b); grid[r][c + strlen(b)] = BF_SYM_MAH; break;
        case E_RSSI: grid[r][c] = BF_SYM_RSSI; snprintf(b, sizeof(b), "%2d", (int)v); put(r, c + 1, b); break;
        case E_LQ: grid[r][c] = BF_SYM_LINK_QUALITY; snprintf(b, sizeof(b), "%1d:%2d", 2, (int)v); put(r, c + 1, b); break;
        case E_ALT: grid[r][c] = BF_SYM_ALTITUDE; snprintf(b, sizeof(b), "%.1f", v); put(r, c + 1, b);
            grid[r][c + 1 + strlen(b)] = BF_SYM_M; break;
        case E_SPD: grid[r][c] = BF_SYM_SPEED; snprintf(b, sizeof(b), "%3d", (int)v); put(r, c + 1, b);
            grid[r][c + 1 + strlen(b)] = BF_SYM_KPH; break;
        case E_SATS: grid[r][c] = BF_SYM_SAT_L; grid[r][c + 1] = BF_SYM_SAT_R; snprintf(b, sizeof(b), "%d", (int)v);
            put(r, c + 2, b); break;
        case E_FLY: grid[r][c] = BF_SYM_FLY_M; snprintf(b, sizeof(b), "%02d:%02d", (int)v / 60, (int)v % 60);
            put(r, c + 1, b); break;
        case E_DIST: grid[r][c] = BF_SYM_HOMEFLAG;
            if (v < 1000) { snprintf(b, sizeof(b), "%d", (int)v); put(r, c + 1, b); grid[r][c + 1 + strlen(b)] = BF_SYM_M; }
            else { snprintf(b, sizeof(b), "%.2f", v / 1000); put(r, c + 1, b); grid[r][c + 1 + strlen(b)] = BF_SYM_KM; }
            break;
        case E_MODE: put(r, c, t->text[e]); break;
        case E_VTX: snprintf(b, sizeof(b), "R:1:%s", t->text[e]); put(r, c, b); break;
        case E_WARN: put(r, c, t->text[e]); break;
        }
    }
}

/* Betaflight's stick menu or statistics: cleared, text only. */
static void render_menu(int page) {
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) grid[r][c] = 0x20;
    static const char *const kPage[][6] = {
        {"-- MAIN --", ">PROFILE", " FEATURES", " OSD", " FC&FIRMWARE", " SAVE/EXIT"},
        {"QUICK MENU", ">VTX BAND     R", " VTX CHAN     1", " VTX POWER  25", " RATES", " EXIT"},
        {"--- STATS ---", "MIN BATTERY  : 14.80", "MAX SPEED    : 112", "MAX ALTITUDE : 42.0", "", ""},
    };
    for (int i = 0; i < 6; i++) put(4 + i, 16, kPage[page % 3][i]);
    if (page % 3 == 2) { put(10, 16, "USED MAH     : 1250"); grid[10][35] = BF_SYM_MAH; }
}

/* The values the reader should give for what render() wrote. */
static float shown_value(int e, float v) {
    char b[24];
    switch (e) {
    case E_PACK: case E_CELL: volt_text(e, v, b, sizeof(b)); return strtof(b, NULL);
    case E_AMPS: return (float)((int)(v * 100) / 100) + (float)((int)(v * 100) % 100) / 100.0f;
    case E_ALT: snprintf(b, sizeof(b), "%.1f", v); return strtof(b, NULL);
    case E_DIST: if (v < 1000) return (float)(int)v;
        snprintf(b, sizeof(b), "%.2f", v / 1000); return strtof(b, NULL) * 1000.0f;
    default: return (float)(int)v;
    }
}

static const airy_fc_value_t *field(const airy_fc_telem_t *t, int e) {
    switch (e) {
    case E_PACK: return &t->pack_v; case E_CELL: return &t->cell_v; case E_AMPS: return &t->amps;
    case E_MAH: return &t->mah; case E_RSSI: return &t->rssi_pct; case E_LQ: return &t->lq_pct;
    case E_ALT: return &t->alt_m; case E_SPD: return &t->speed_kmh; case E_SATS: return &t->sats;
    case E_FLY: return &t->fly_s; case E_DIST: return &t->dist_m; default: return NULL;
    }
}

/* Everything a rendered frame put on the screen, as seen at 'now'. */
static void remember_frame(const truth_t *vis, uint64_t now) {
    for (int e = 0; e < E_N; e++) {
        if (!vis->shown[e]) continue;
        const char *s = e == E_MODE || e == E_VTX ? vis->text[e] : NULL;
        char word[16] = "", pw[16];
        if (e == E_WARN) {
            for (int k = 0; k < NWARN; k++)
                if (!strcmp(kWarn[k].bf, vis->text[e])) snprintf(word, sizeof(word), "%s", kWarn[k].word);
            s = word;
            if (warn_batt(vis->text[e])) remember(E_BATT, now, (float)warn_batt(vis->text[e]), NULL);
        }
        if (e == E_VTX) {
            bool num = true;
            for (const char *c = s; *c; c++) if (*c < '0' || *c > '9') num = false;
            snprintf(pw, sizeof(pw), num ? "%smW" : "%s", s);
            s = pw;
        }
        remember(e, now, shown_value(e, vis->v[e]), s);
    }
}

static long fail_count;
#define CHECK(cond, ...) do { if (!(cond)) { fail_count++; if (fail_count <= 25) { \
    fprintf(stderr, "FAIL frame %ld t=%llu: ", frame, (unsigned long long)now); fprintf(stderr, __VA_ARGS__); \
    fputc('\n', stderr); } } } while (0)

static void check_terminated(const char *s, size_t n) { assert(memchr(s, 0, n) != NULL); }

int main(int argc, char **argv) {
    const long frames = argc > 1 ? atol(argv[1]) : 500000;
    if (argc > 2) rng ^= (uint64_t)atoll(argv[2]) * 0x2545F4914F6CDD1Dull;
    const bool glitch = argc > 3 && atoi(argv[3]);

    truth_t t; memset(&t, 0, sizeof(t));
    int cells = 4;
    float cell = 4.2f;
    t.v[E_MAH] = 0; t.v[E_FLY] = 0; t.v[E_SATS] = 12; t.v[E_RSSI] = 99; t.v[E_LQ] = 99;
    strcpy(t.text[E_MODE], "ACRO"); strcpy(t.text[E_VTX], "25");
    for (int e = 0; e < E_N; e++) t.shown[e] = e != E_WARN && e != E_BATT;
    layout();

    airy_fc_telem_t fc; airy_fc_telem_reset(&fc);
    uint64_t now = 10000, grid_at = 0, freeze_until = 0, blank_until = 0, novariant_until = 0;
    long checks = 0, clean_frames = 0, reads = 0, tears = 0, freezes = 0, reboots = 0;
    truth_t prev_vis; memset(&prev_vis, 0, sizeof(prev_vis));
    bool prev_blank = true;
    uint64_t menu_until = 0; int menu_page = 0; long menu_frames = 0;
    long frame;
    for (frame = 0; frame < frames; frame++) {
        /* ---- clock ---- */
        now += 16 + below(110);
        if (glitch && below(5000) == 0) now -= below(3000);
        if (below(20000) == 0) now += 30000 + below(600000);      /* a long pause (menu, no video) */

        /* ---- the flight ---- */
        if (below(30000) == 0) { cells = (int)(1 + below(6)); cell = frand(3.6f, 4.35f); }   /* new pack */
        cell -= frand(0, 0.0006f); if (cell < 3.0f) cell = 4.2f;
        const float sag = frand(0, 0.4f);
        t.v[E_CELL] = cell - sag;
        t.v[E_PACK] = t.v[E_CELL] * (float)cells;
        t.v[E_AMPS] = fmaxf(0, fminf(180, t.v[E_AMPS] + frand(-4, 4)));
        t.v[E_MAH] += t.v[E_AMPS] * 0.01f; if (t.v[E_MAH] > 9999) t.v[E_MAH] = 0;
        t.v[E_RSSI] = fmaxf(0, fminf(99, t.v[E_RSSI] + frand(-3, 3)));
        t.v[E_LQ] = fmaxf(0, fminf(99, t.v[E_LQ] + frand(-3, 3)));
        t.v[E_ALT] = fmaxf(-50, fminf(900, t.v[E_ALT] + frand(-2, 2)));
        t.v[E_SPD] = fmaxf(0, fminf(220, t.v[E_SPD] + frand(-6, 6)));
        if (below(200) == 0) t.v[E_SATS] = (float)below(30);
        t.v[E_FLY] = fminf(99 * 60 + 59, t.v[E_FLY] + 0.05f);
        t.v[E_DIST] = fmaxf(0, fminf(9000, t.v[E_DIST] + frand(-15, 16)));
        if (below(400) == 0) strcpy(t.text[E_MODE], kModes[below(8)]);
        if (below(600) == 0) strcpy(t.text[E_VTX], kPwr[below(5)]);
        if (below(300) == 0) {
            t.shown[E_WARN] = !t.shown[E_WARN];
            if (t.shown[E_WARN]) strcpy(t.text[E_WARN], kWarn[below(NWARN)].bf);
        }
        if (below(3000) == 0) layout();                           /* the pilot edits the OSD */

        truth_t vis = t;
        for (int e = 0; e < E_N; e++) {
            if (below(400) == 0) vis.shown[e] = false;            /* Betaflight blinks an element */
            /* 1S: pack and cell are the same reading; show only one. */
            if (cells == 1 && e == E_PACK) vis.shown[e] = false;
            if (e == E_LQ && vis.v[e] < 0) vis.shown[e] = false;
        }

        /* ---- the link ---- */
        if (now >= freeze_until && below(1500) == 0) { freeze_until = now + below(5000); freezes++; }
        if (below(4000) == 0) { blank_until = now + below(3000); reboots++; }
        if (below(3000) == 0) novariant_until = now + below(3000);
        if (below(5000) == 0) { menu_until = now + below(8000); menu_page = (int)below(3); }
        const bool frozen = now < freeze_until, blank = now < blank_until, menu = !blank && now < menu_until;
        if (menu) for (int e = 0; e < E_N; e++) vis.shown[e] = false;
        bool torn = false;
        if (!frozen) {
            /* A torn frame keeps some rows of the last complete one. */
            memcpy(prev, grid, sizeof(prev));
            if (blank) for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) grid[r][c] = 0x20;
            else if (menu) render_menu(menu_page);
            else render(&vis);
            memcpy(shown_grid, grid, sizeof(grid));
            if (below(8) == 0) {
                torn = true; tears++;
                for (int r = 0; r < ROWS; r++) if (below(3) == 0) memcpy(shown_grid[r], prev[r], sizeof(prev[r]));
                if (!prev_blank) remember_frame(&prev_vis, now);
            }
            if (glitch && below(4) == 0) shown_grid[below(ROWS)][below(COLS)] = (uint16_t)rnd();
            grid_at = now;
            if (!blank) remember_frame(&vis, now);
            if (menu && menu_page % 3 == 2) remember(E_MAH, now, 1250, NULL);   /* the stats' USED MAH line */
            prev_vis = vis; prev_blank = blank;
        }
        const char *variant = now < novariant_until ? NULL : "BTFL";

        /* ---- the reader ---- */
        if (getenv("FS_DUMP") && labs(frame - atol(getenv("FS_DUMP"))) <= 2) {
            fprintf(stderr, "frame %ld cells=%d torn=%d frozen=%d blank=%d menu=%d variant=%s grid_at=%llu\n", frame, cells, torn,
                    frozen, blank, menu, variant ? variant : "-", (unsigned long long)grid_at);
            fprintf(stderr, "  truth pack %.3f(%d) cell %.3f(%d)\n", vis.v[E_PACK], vis.shown[E_PACK], vis.v[E_CELL], vis.shown[E_CELL]);
            for (int r = 0; r < ROWS; r++) {
                bool v = false;
                for (int c = 0; c < COLS; c++) v |= shown_grid[r][c] == BF_SYM_VOLT;
                if (!v) continue;
                fprintf(stderr, "  row %2d: ", r);
                for (int c = 0; c < COLS; c++) {
                    const uint16_t ch = shown_grid[r][c];
                    if (ch >= 0x20 && ch < 0x7F) fputc(ch, stderr); else fprintf(stderr, "<%02X>", ch);
                }
                fputc('\n', stderr);
            }
        }
        airy_fc_telem_t a = fc, b = fc;
        airy_fc_osd_parse(&shown_grid[0][0], ROWS, COLS, variant, grid_at, now, &a);
        airy_fc_osd_parse(&shown_grid[0][0], ROWS, COLS, variant, grid_at, now, &b);
        CHECK(memcmp(&a, &b, sizeof(a)) == 0, "reader not deterministic");
        fc = a;
        checks++;

        check_terminated(fc.mode, sizeof(fc.mode));
        check_terminated(fc.vtx_pwr, sizeof(fc.vtx_pwr));
        check_terminated(fc.warn, sizeof(fc.warn));
        CHECK(isfinite(fc.sag_avg), "sag not finite");
        for (int e = 0; e < E_N; e++) {
            const airy_fc_value_t *f = field(&fc, e);
            if (!f || !f->have) continue;
            CHECK(isfinite(f->value), "%s not finite", kName[e]);
            CHECK(now - f->at <= AIRY_FC_HOLD_MS, "%s held %llu ms", kName[e], (unsigned long long)(now - f->at));
            if (!glitch) {
                const float tol = e == E_DIST ? 0.6f : 0.006f;
                CHECK(seen(e, now, f->value, NULL, tol), "%s = %.3f was never shown", kName[e], f->value);
            }
        }
        if (fc.have_mode) {
            CHECK(now - fc.mode_at <= AIRY_FC_HOLD_MS, "mode held");
            if (!glitch) CHECK(seen(E_MODE, now, 0, fc.mode, 0), "mode %s never shown", fc.mode);
        }
        if (fc.have_vtx_pwr) {
            CHECK(now - fc.vtx_pwr_at <= AIRY_FC_HOLD_MS, "vtx power held");
            if (!glitch) CHECK(seen(E_VTX, now, 0, fc.vtx_pwr, 0), "vtx power %s never shown", fc.vtx_pwr);
        }
        if (fc.warn_level) {
            CHECK(now - fc.warn_at <= AIRY_FC_HOLD_MS, "warning held");
            if (!glitch) CHECK(seen(E_WARN, now, 0, fc.warn, 0), "warning %s never shown", fc.warn);
        }
        if (fc.batt_alert) {
            CHECK(now - fc.alert_at <= AIRY_FC_HOLD_MS, "battery warning held");
            if (!glitch) CHECK(seen(E_BATT, now, (float)fc.batt_alert, NULL, 0), "battery warning %d never shown", fc.batt_alert);
        }
        if (fc.status == AIRY_FC_UNSUPPORTED) CHECK(!fc.cell_v.have && !fc.warn_level, "unsupported keeps data");

        /* Nothing missed: a clean, fresh frame is read exactly. */
        const bool clean = !glitch && !frozen && !blank && !torn && variant && fc.fresh;
        if (clean && menu) {
            menu_frames++;
            CHECK(fc.fc_screen && fc.fc_screen_at == now, "Betaflight menu/stats page %d not seen as its screen", menu_page);
        }
        if (clean && !menu) {
            bool live = false;
            for (int e = 0; e < E_N; e++) live |= vis.shown[e] && e != E_MAH && e != E_WARN && e != E_BATT && e != E_MODE && e != E_VTX;
            if (live) CHECK(!(fc.fc_screen && fc.fc_screen_at == now), "flight screen taken for a Betaflight screen");
        }
        if (clean) {
            clean_frames++;
            for (int e = 0; e < E_N; e++) {
                if (!vis.shown[e]) continue;
                const airy_fc_value_t *f = field(&fc, e);
                const float want = shown_value(e, vis.v[e]);
                if (f) {
                    const float tol = e == E_DIST ? 0.6f : 0.006f;
                    CHECK(f->have && fabsf(f->value - want) <= tol && f->at == now,
                          "%s shows %.3f, read %s %.3f", kName[e], want, f->have ? "" : "(none)", f->value);
                    reads++;
                } else if (e == E_MODE) {
                    CHECK(fc.have_mode && !strcmp(fc.mode, vis.text[e]), "mode shows %s, read %s", vis.text[e],
                          fc.have_mode ? fc.mode : "(none)");
                } else if (e == E_VTX) {
                    CHECK(fc.have_vtx_pwr && fc.vtx_pwr_at == now, "vtx %s not read", vis.text[e]);
                } else if (e == E_WARN && warn_batt(vis.text[e])) {
                    CHECK(fc.batt_alert == warn_batt(vis.text[e]) && fc.alert_at == now, "battery warning %s not read",
                          vis.text[e]);
                } else if (e == E_WARN) {
                    CHECK(fc.warn_level && fc.warn_at == now, "warning %s not read", vis.text[e]);
                }
            }
        }

        /* ---- the binding ---- */
        airy_diag_snapshot_t s; memset(&s, 0, sizeof(s));
        s.source = AIRY_SRC_HDZERO;
        s.rx_valid[0] = s.rx_valid[1] = !blank;
        for (int i = 0; i < 4; i++) s.rx_rssi[i] = (uint8_t)(0x10 + below(0x80));
        s.vlq = blank ? 0 : (int)below(9);
        s.llock = !blank;
        s.vtx_temp_raw = (uint8_t)(0x80 | below(9));
        snprintf(s.channel, sizeof(s.channel), "R1");
        s.channel_mhz = 5658;
        s.cam_mode = 0; s.cam_reported = variant != NULL;
        s.goggle_temp_decic = 450; s.input_mv = 16000; s.rec_active = below(2);
        static airy_metrics_t m;
        airy_canopy_panel_t l1, r1, l2, r2;
        memset(&l1, 0, sizeof(l1)); memset(&r1, 0, sizeof(r1)); memset(&l2, 0, sizeof(l2)); memset(&r2, 0, sizeof(r2));
        airy_canopy_bind(&s, &m, &fc, now, &l1, &r1);
        airy_canopy_bind(&s, &m, &fc, now, &l2, &r2);
        CHECK(!memcmp(&l1, &l2, sizeof(l1)) && !memcmp(&r1, &r2, sizeof(r1)), "binding not deterministic");
        for (int i = 0; i < AIRY_CANOPY_TRACKS; i++)
            CHECK(l1.tracks[i].level >= 0 && l1.tracks[i].level <= 1 && r1.tracks[i].level >= 0 && r1.tracks[i].level <= 1,
                  "track level out of range");
        check_terminated(l1.state, sizeof(l1.state));
        /* A Betaflight warning on screen must reach the state slot (or the
         * pack warning that outranks it). */
        if (fc.status == 0 && fc.warn_level == 2) CHECK(l1.state_alert == 2, "critical warning %s not in the state slot", fc.warn);
        if (fc.status == 0 && fc.batt_alert) CHECK(l1.state_alert >= fc.batt_alert, "battery warning %d not in the state slot (%s %d)",
                                                    fc.batt_alert, l1.state, l1.state_alert);
        if (fc.status == 0 && fc.batt_alert == 2 && fc.cell_v.have) CHECK(l1.figures[0].alert == 2, "LAND NOW does not colour the cell");
    }
    printf("fuzz_stateful: %ld frames (glitch %d): %ld clean frames, %ld exact reads, %ld tears, %ld freezes, %ld reboots,"
           " ambiguous %u, menu frames %ld\n", frames, glitch, clean_frames, reads, tears, freezes, reboots, fc.ambiguous, menu_frames);
    if (fail_count) { printf("fuzz_stateful: %ld FAILURES\n", fail_count); return 1; }
    puts("fuzz_stateful: invariants held PASS");
    return 0;
}
