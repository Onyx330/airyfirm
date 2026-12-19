/* AIRYFIRM V4 phase 3 - Betaflight OSD glyph-grid reader. See airy_fc_osd.h. */
#include "airy_fc_osd.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define MAX_HITS 4

typedef struct { int n; float v[MAX_HITS]; int dec[MAX_HITS]; } hits_t;

static void add(hits_t *h, float v, int dec) {
    if (h->n < MAX_HITS) { h->v[h->n] = v; h->dec[h->n] = dec; }
    h->n++;
}

static bool is_digit(uint16_t c) { return c >= '0' && c <= '9'; }

/* A Betaflight number starting at row[p]: optional spaces (%3u padding),
 * optional '-', digits, optional '.' digits. Returns the index after it, or
 * -1. */
static int number_fwd(const uint16_t *row, int cols, int p, float *v, int *dec) {
    while (p < cols && row[p] == ' ') p++;
    bool neg = false;
    if (p < cols && row[p] == '-') { neg = true; p++; }
    if (p >= cols || !is_digit(row[p])) return -1;
    long ip = 0; int nd = 0;
    while (p < cols && is_digit(row[p]) && nd < 7) { ip = ip * 10 + (row[p] - '0'); p++; nd++; }
    if (p < cols && is_digit(row[p])) return -1;           /* too long */
    float f = 0, scale = 1; int d = 0;
    if (p + 1 < cols && row[p] == '.' && is_digit(row[p + 1])) {
        p++;
        while (p < cols && is_digit(row[p]) && d < 3) { scale /= 10; f += (row[p] - '0') * scale; p++; d++; }
        if (p < cols && is_digit(row[p])) return -1;
    }
    *v = (float)ip + f;
    if (neg) *v = -*v;
    *dec = d;
    return p;
}

/* The number that ends right before row[end] (its unit symbol). */
static bool number_back(const uint16_t *row, int cols, int end, float *v, int *dec) {
    int s = end - 1;
    while (s >= 0 && (is_digit(row[s]) || row[s] == '.')) s--;
    if (s >= 0 && row[s] == '-') s--;
    const int start = s + 1;
    if (start >= end) return false;
    float val; int d;
    const int stop = number_fwd(row, cols, start, &val, &d);
    if (stop != end) return false;
    *v = val; *dec = d;
    return true;
}

static bool word_char(uint16_t c) { return (c >= 'A' && c <= 'Z') || is_digit(c) || c == '_'; }  /* "NOT_DISARMED" */
static bool bounded(const uint16_t *row, int cols, int p, int len) {
    return (p == 0 || !word_char(row[p - 1])) && (p + len >= cols || !word_char(row[p + len]));
}

static bool word_at(const uint16_t *row, int cols, int p, const char *w) {
    for (int k = 0; w[k]; k++)
        if (p + k >= cols || row[p + k] != (uint8_t)w[k]) return false;
    return true;
}

/* One distinct value from the hits, or none (no hit, or ambiguous). */
static bool single(const hits_t *h, float *v, uint32_t *ambiguous) {
    if (h->n <= 0) return false;
    if (h->n > MAX_HITS) { (*ambiguous)++; return false; }
    for (int i = 1; i < h->n; i++)
        if (h->v[i] != h->v[0]) { (*ambiguous)++; return false; }
    *v = h->v[0];
    return true;
}

static void update(airy_fc_value_t *f, bool found, float v, float lo, float hi, uint64_t now) {
    if (found && v >= lo && v <= hi) {
        f->have = true; f->value = v; f->at = now;
    } else if (f->have && now - f->at > AIRY_FC_HOLD_MS) {
        f->have = false;
    }
}

void airy_fc_telem_reset(airy_fc_telem_t *t) {
    memset(t, 0, sizeof(*t));
    t->status = AIRY_FC_NO_GRID;
}

/* Betaflight 4.5.3 osd_warnings.c texts (and the RXLOSS arming flag), with
 * the Canopy's word for each; the first match of the highest level wins. */
static const struct { const char *bf, *word; int level; } kWarnings[] = {
    {"FAIL SAFE", "FAILSAFE", 2},       {"RXLOSS", "RX LOSS", 2},
    {"CRASH FLIP", "CRASH FLIP", 1},    {"RSSI LOW", "RSSI LOW", 1},
    {"RSSI DBM", "RSSI LOW", 1},        {"RSNR LOW", "RSNR LOW", 1},
    {"LINK QUALITY", "RC LINK LOW", 1}, {"CPU OVERLOAD", "CPU OVERLOAD", 1},
    {"BATT < FULL", "BATT NOT FULL", 1}, {"OVER CAP", "OVER CAP", 1},
    {"RESCUE N/A", "RESCUE N/A", 1},    {"RESCUE OFF", "RESCUE OFF", 1},
    {"HEADFREE", "HEADFREE", 1},        {"RCSMOOTHING", "RC SMOOTHING", 1},
};

/* "ESC 1R 2T" (DShot) or "ESC1T34" (ESC sensor): a motor flagged for RPM,
 * temperature or current. */
static bool esc_warning(const uint16_t *row, int cols, int p) {
    if (!word_at(row, cols, p, "ESC") || (p > 0 && word_char(row[p - 1]))) return false;
    bool flag = false;
    int q = p + 3;
    for (; q < cols && q < p + 3 + 24; q++) {
        if (row[q] == 'R' || row[q] == 'T' || row[q] == 'C') flag = true;
        else if (!is_digit(row[q]) && row[q] != ' ') break;
    }
    return flag && (q >= cols || !word_char(row[q]));
}

/* A title line of Betaflight's own screens: "-- MAIN --", "--- STATS ---". */
static bool screen_title(const uint16_t *row, int cols, int p) {
    return word_at(row, cols, p, "-- ") && p + 3 < cols && row[p + 3] >= 'A' && row[p + 3] <= 'Z';
}

/* osdElementVtxChannel: "%c:%s:%s" band letter, channel name, power label,
 * optionally ":P" (pit) or ":D"; "-:-:-:L" when locked. Returns the label
 * length (0: not this element). */
static int vtx_element(const uint16_t *row, int cols, int p, char *label, size_t n, bool *pit) {
    if (p > 0 && ((row[p - 1] >= 'A' && row[p - 1] <= 'Z') || is_digit(row[p - 1]))) return 0;
    if (p + 4 >= cols || row[p + 1] != ':') return 0;
    int q = p + 2, ch = 0;
    while (q < cols && is_digit(row[q]) && ch < 2) { q++; ch++; }
    if (!ch || q >= cols || row[q] != ':') return 0;
    q++;
    size_t k = 0;
    while (q < cols && k + 1 < n && row[q] > 0x20 && row[q] < 0x7F && row[q] != ':' && k < 4) label[k++] = (char)row[q++];
    label[k] = 0;
    if (!k) return 0;
    *pit = q + 1 < cols && row[q] == ':' && row[q + 1] == 'P';
    return (int)k;
}

static const char *const kModes[] = {"!FS!", "RESC", "HEAD", "ANGL", "HOR", "ATRN", "AIR", "ACRO"};

void airy_fc_osd_parse(const uint16_t *cells, int rows, int cols, const char *variant,
                       uint64_t grid_at, uint64_t now, airy_fc_telem_t *t) {
    if (!t) return;
    if (!variant || strncmp(variant, "BTFL", 4)) {
        const uint32_t amb = t->ambiguous;
        airy_fc_telem_reset(t);
        t->status = AIRY_FC_UNSUPPORTED;
        t->ambiguous = amb;
        return;
    }
    t->fresh = cells && rows > 0 && cols > 0 && grid_at && now >= grid_at && now - grid_at <= AIRY_FC_FRESH_MS;
    t->status = t->fresh ? 0 : AIRY_FC_NO_GRID;
    if (t->fresh) {
        uint32_t h = 2166136261u;
        for (size_t i = 0; i < (size_t)rows * cols; i++) h = (h ^ cells[i]) * 16777619u;
        if (h != t->grid_hash || !t->changed_at || now < t->changed_at) { t->grid_hash = h; t->changed_at = now; }
    } else t->changed_at = 0;
    t->still = t->fresh && now - t->changed_at >= AIRY_FC_STILL_MS;

    hits_t volt = {0}, amps = {0}, mah = {0}, rssi = {0}, lq = {0}, alt = {0}, spd = {0}, sats = {0}, fly = {0}, dist = {0};
    char pwr[8] = ""; int pwr_hits = 0; bool pwr_amb = false, pit = false;
    int warn_level = 0; const char *warn = NULL;
    int mode_hits = 0; const char *mode = NULL; bool mode_amb = false;
    bool disarmed = false; int alert = 0;
    int text_cells = 0; bool title = false;
    if (t->fresh) {
        for (int r = 0; r < rows; r++) {
            const uint16_t *row = cells + (size_t)r * cols;
            for (int p = 0; p < cols; p++) {
                const uint16_t c = row[p];
                if ((c >= 'A' && c <= 'Z') || is_digit(c)) text_cells++;
                if (c == '-' && screen_title(row, cols, p)) title = true;
                float v; int d, q;
                if (c >= BF_SYM_BATT_FULL && c <= BF_SYM_MAIN_BATT) {
                    q = number_fwd(row, cols, p + 1, &v, &d);
                    if (q > 0 && q < cols && row[q] == BF_SYM_VOLT && d >= 1) add(&volt, v, d);
                } else if (c == BF_SYM_AMP && number_back(row, cols, p, &v, &d) && d == 2) {
                    add(&amps, v, d);
                } else if (c == BF_SYM_MAH && number_back(row, cols, p, &v, &d) && d == 0) {
                    add(&mah, v, d);
                } else if (c == BF_SYM_RSSI) {
                    q = number_fwd(row, cols, p + 1, &v, &d);
                    if (q > 0 && d == 0) add(&rssi, v, 0);
                } else if (c == BF_SYM_LINK_QUALITY) {
                    /* CRSF "%1d:%2d" (rf mode : 0-99), GHST "%2d" (0-100),
                     * otherwise "%1d" on a 0-9 scale. */
                    if (p + 2 < cols && is_digit(row[p + 1]) && row[p + 2] == ':') {
                        q = number_fwd(row, cols, p + 3, &v, &d);
                        if (q > 0 && d == 0) add(&lq, v, 0);
                    } else if (p + 2 < cols && (row[p + 1] == ' ' || is_digit(row[p + 1])) && is_digit(row[p + 2])) {
                        q = number_fwd(row, cols, p + 1, &v, &d);
                        if (q > 0 && d == 0) add(&lq, v, 0);
                    } else if (p + 1 < cols && is_digit(row[p + 1])) {
                        add(&lq, (float)((row[p + 1] - '0') * 10), 0);   /* 0-9 scale, as percent */
                    }
                } else if (c == BF_SYM_ALTITUDE) {
                    q = number_fwd(row, cols, p + 1, &v, &d);
                    if (q > 0 && q < cols && row[q] == BF_SYM_M) add(&alt, v, d);
                    else if (q > 0 && q < cols && row[q] == BF_SYM_FT) add(&alt, v * 0.3048f, d);
                } else if (c == BF_SYM_HOMEFLAG) {
                    /* osdFormatDistanceString: m / ft whole, km / mi with 1-2 decimals. */
                    q = number_fwd(row, cols, p + 1, &v, &d);
                    if (q > 0 && q < cols) {
                        if (row[q] == BF_SYM_M && d == 0) add(&dist, v, 0);
                        else if (row[q] == BF_SYM_FT && d == 0) add(&dist, v * 0.3048f, 0);
                        else if (row[q] == BF_SYM_KM && d >= 1) add(&dist, v * 1000.0f, 0);
                        else if (row[q] == BF_SYM_MILES && d >= 1) add(&dist, v * 1609.344f, 0);
                    }
                } else if (c == BF_SYM_SPEED) {
                    q = number_fwd(row, cols, p + 1, &v, &d);
                    if (q > 0 && q < cols && d == 0 && row[q] == BF_SYM_KPH) add(&spd, v, 0);
                    else if (q > 0 && q < cols && d == 0 && row[q] == BF_SYM_MPH) add(&spd, v * 1.609344f, 0);
                } else if (c == BF_SYM_SAT_L && p + 1 < cols && row[p + 1] == BF_SYM_SAT_R) {
                    q = number_fwd(row, cols, p + 2, &v, &d);
                    if (q > 0 && d == 0) add(&sats, v, 0);
                } else if (c == BF_SYM_FLY_M) {
                    /* "%02d:%02d", optionally ".%01d" / ".%02d" */
                    if (p + 5 < cols && is_digit(row[p + 1]) && is_digit(row[p + 2]) && row[p + 3] == ':' &&
                        is_digit(row[p + 4]) && is_digit(row[p + 5])) {
                        const int mm = (row[p + 1] - '0') * 10 + (row[p + 2] - '0');
                        const int ss = (row[p + 4] - '0') * 10 + (row[p + 5] - '0');
                        if (ss < 60) add(&fly, (float)(mm * 60 + ss), 0);
                    }
                } else if ((c >= 'A' && c <= 'Z') || c == '!') {
                    if (word_at(row, cols, p, "DISARMED") && bounded(row, cols, p, 8)) disarmed = true;
                    if (word_at(row, cols, p, "LOW BATTERY")) alert = alert > 1 ? alert : 1;
                    if (word_at(row, cols, p, "LAND NOW")) alert = 2;
                    for (unsigned k = 0; k < sizeof(kWarnings) / sizeof(kWarnings[0]); k++) {
                        if (kWarnings[k].level > warn_level && word_at(row, cols, p, kWarnings[k].bf) &&
                            bounded(row, cols, p, (int)strlen(kWarnings[k].bf))) {
                            warn_level = kWarnings[k].level;
                            warn = kWarnings[k].word;
                        }
                    }
                    if (warn_level < 1 && c == 'E' && esc_warning(row, cols, p)) { warn_level = 1; warn = "ESC WARN"; }
                    if (warn_level < 1 && word_at(row, cols, p, "CORE ") && bounded(row, cols, p, 4) &&
                        p + 5 < cols && row[p + 5] == BF_SYM_TEMPERATURE) { warn_level = 1; warn = "CORE HOT"; }
                    char label[8]; bool is_pit = false;
                    if (c != '!' && vtx_element(row, cols, p, label, sizeof(label), &is_pit)) {
                        if (pwr_hits && strcmp(pwr, label)) pwr_amb = true;
                        memcpy(pwr, label, sizeof(pwr));
                        pit = is_pit;
                        pwr_hits++;
                    }
                    for (unsigned k = 0; k < sizeof(kModes) / sizeof(kModes[0]); k++) {
                        const int len = (int)strlen(kModes[k]);
                        if (word_at(row, cols, p, kModes[k]) && bounded(row, cols, p, len)) {
                            if (mode && strcmp(mode, kModes[k])) mode_amb = true;
                            mode = kModes[k];
                            mode_hits++;
                        }
                    }
                }
            }
        }
    }

    /* Betaflight's own screen: a title line, or a fresh grid with text and no
     * live element. Words do not count as live - a menu page can hold "AIR"
     * or "HEAD" - nor does mAh, which can end a statistics line. Nothing on
     * such a screen is a flight mode or a VTX element. */
    const int live = volt.n + amps.n + rssi.n + lq.n + alt.n + spd.n + sats.n + fly.n + dist.n;
    if (t->fresh && (title || (live == 0 && text_cells >= AIRY_FC_SCREEN_TEXT))) {
        t->fc_screen = true; t->fc_screen_at = now;
        if (title) { mode = NULL; pwr_hits = 0; }
    } else if (t->fc_screen && now - t->fc_screen_at > AIRY_FC_HOLD_MS) t->fc_screen = false;

    /* Voltage: Betaflight's main battery element and average cell element
     * both read battery-symbol, number, VOLT. The cell has two decimals and a
     * cell's range; the pack has one decimal from 10 V. */
    float v;
    bool have_cell = false, have_pack = false;
    float cell = 0, pack = 0;
    /* osdPrintFloat: the pack with 1 decimal from 10 V, 2 below; the cell
     * always with 2. Anything else is not a Betaflight voltage. */
#define IS_CELL(i) (volt.dec[i] == 2 && volt.v[i] <= 4.6f)
#define IS_PACK(i) ((volt.dec[i] == 1 && volt.v[i] >= 10.0f) || (volt.dec[i] == 2 && volt.v[i] < 10.0f))
    if (volt.n == 1) {
        if (IS_CELL(0)) { cell = volt.v[0]; have_cell = true; }      /* or a 1S pack: the same reading */
        else if (IS_PACK(0)) { pack = volt.v[0]; have_pack = true; }
    } else if (volt.n == 2) {
        const int lo = volt.v[0] <= volt.v[1] ? 0 : 1, hi = 1 - lo;
        /* A pack is a whole number of cells, two or more (1S shows one
         * reading twice): two cell-sized readings are not a pair. */
        if (IS_CELL(lo) && IS_PACK(hi) && volt.v[hi] >= 1.5f * volt.v[lo]) {
            cell = volt.v[lo]; have_cell = true;
            pack = volt.v[hi]; have_pack = true;
        } else if (volt.v[0] == volt.v[1] && volt.dec[0] == volt.dec[1]) {
            if (IS_CELL(0)) { cell = volt.v[0]; have_cell = true; }
            else if (IS_PACK(0)) { pack = volt.v[0]; have_pack = true; }
        } else {
            t->ambiguous++;
        }
    } else if (volt.n > 2) {
        t->ambiguous++;
    }
#undef IS_CELL
#undef IS_PACK
    update(&t->cell_v, have_cell, cell, 2.5f, 4.6f, now);
    /* CellSag::update (kestrel-gnd ui/hud_battery.cpp), on the grid's
     * freshness as its link, in milliseconds. */
    if (!t->fresh) { t->sag_avg = 0; t->sag_at = 0; }
    else if (have_cell && cell > 2.5f) {
        if (t->sag_at == 0 || now < t->sag_at || now - t->sag_at >= 5000) t->sag_avg = cell;
        else t->sag_avg += (1.0f - expf(-(float)(now - t->sag_at) * 1e-3f / 10.0f)) * (cell - t->sag_avg);
        t->sag_at = now;
    }
    update(&t->pack_v, have_pack, pack, 2.5f, 60.0f, now);
    bool ok;
    ok = single(&amps, &v, &t->ambiguous); update(&t->amps, ok, v, 0, 500, now);
    ok = single(&mah, &v, &t->ambiguous); update(&t->mah, ok, v, 0, 99999, now);
    ok = single(&rssi, &v, &t->ambiguous); update(&t->rssi_pct, ok, v, 0, 99, now);
    ok = single(&lq, &v, &t->ambiguous); update(&t->lq_pct, ok, v, 0, 100, now);
    ok = single(&alt, &v, &t->ambiguous); update(&t->alt_m, ok, v, -1000, 10000, now);
    ok = single(&spd, &v, &t->ambiguous); update(&t->speed_kmh, ok, v, 0, 500, now);
    ok = single(&sats, &v, &t->ambiguous); update(&t->sats, ok, v, 0, 64, now);
    ok = single(&fly, &v, &t->ambiguous); update(&t->fly_s, ok, v, 0, 99 * 60 + 59, now);

    if (mode && !mode_amb) {
        t->have_mode = true; t->mode_at = now;
        strncpy(t->mode, mode, sizeof(t->mode) - 1);
        t->mode[sizeof(t->mode) - 1] = 0;
    } else {
        if (mode_amb) t->ambiguous++;
        if (t->have_mode && now - t->mode_at > AIRY_FC_HOLD_MS) t->have_mode = false;
    }
    (void)mode_hits;
    ok = single(&dist, &v, &t->ambiguous); update(&t->dist_m, ok, v, 0, 200000, now);
    if (pwr_hits && !pwr_amb) {
        /* A numeric label is the mW of the VTX table ("25", "200"); else as written ("MAX"). */
        bool numeric = true;
        for (const char *c = pwr; *c; c++) if (*c < '0' || *c > '9') numeric = false;
        snprintf(t->vtx_pwr, sizeof(t->vtx_pwr), numeric ? "%smW" : "%s", pwr);
        t->have_vtx_pwr = true; t->vtx_pit = pit; t->vtx_pwr_at = now;
    } else {
        if (pwr_amb) t->ambiguous++;
        if (t->have_vtx_pwr && now - t->vtx_pwr_at > AIRY_FC_HOLD_MS) t->have_vtx_pwr = t->vtx_pit = false;
    }
    if (warn) {
        t->warn_level = warn_level; t->warn_at = now;
        snprintf(t->warn, sizeof(t->warn), "%s", warn);
    } else if (t->warn_level && now - t->warn_at > AIRY_FC_HOLD_MS) {
        t->warn_level = 0; t->warn[0] = 0;
    }
    if (disarmed) { t->disarmed = true; t->disarmed_at = now; }
    else if (t->disarmed && now - t->disarmed_at > AIRY_FC_HOLD_MS) t->disarmed = false;
    if (alert) { t->batt_alert = alert; t->alert_at = now; }
    else if (t->batt_alert && now - t->alert_at > AIRY_FC_HOLD_MS) t->batt_alert = 0;
}

float airy_fc_cell_level(float cell_v) {
    if (cell_v <= 2.5f) return 0;
    const float l = (cell_v - 3.3f) / 0.9f;
    return l < 0 ? 0 : l > 1 ? 1 : l;
}

float airy_fc_sag_level(const airy_fc_telem_t *t) {
    if (!t || t->sag_avg <= 0 || !t->cell_v.have || t->cell_v.value <= 2.5f) return 0;
    const float l = (t->sag_avg - t->cell_v.value) / 0.5f;
    return l < 0 ? 0 : l > 1 ? 1 : l;
}
