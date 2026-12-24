/* AIRYFIRM V4 - see airy_fc_label.h. */
#include "airy_fc_label.h"
#include <stdio.h>
#include <string.h>
#include "airy_fc_mask.h"

#define JOIN_GAP 2
#define GAP_MS   600   /* a missed sample or two: the rows arrive one by one */

static bool blank(uint16_t c) { return c == 0x20 || c == 0; }
static bool is(const uint16_t *t, int n, const char *w) {
    if ((int)strlen(w) != n) return false;
    for (int i = 0; i < n; i++) if (t[i] != (uint8_t)w[i]) return false;
    return true;
}

/* Every word osd_warnings.c, the arming flags (runtime_config.c), the modes and
 * the state elements of 4.5.3 can write. */
static const char *const kWords[] = {
    "BEACON", "ARM", "FAIL", "SAFE", "CRASH", "FLIP", "SWITCH", "LAUNCH", "RSSI", "DBM", "RSNR", "LOW", "LINK", "QUALITY",
    "LAND", "NOW", "CPU", "OVERLOAD", "RESCUE", "N/A", "OFF", "HEADFREE", "CORE", "ESC", "BATTERY", "BATT", "RCSMOOTHING",
    "OVER", "CAP", "CONTINUE", "FULL", "NOGYRO", "FAILSAFE", "RXLOSS", "BADRX", "NOT_DISARMED", "BOXFAILSAFE", "RUNAWAY",
    "THROTTLE", "ANGLE", "BOOTGRACE", "NOPREARM", "LOAD", "CALIB", "CLI", "CMS", "BST", "MSP", "PARALYZE", "GPS",
    "RESCUE_SW", "DSHOT_TELEM", "REBOOT_REQD", "DSHOT_BBANG", "NO_ACC_CAL", "MOTOR_PROTO", "ARMSWITCH", "ARM_SWITCH",
    "FLIP_SWITCH", "ALTHOLD", "POSHOLD", "!FS!", "RESC", "ARMED", "DISARMED", "READY", "ACRO", "AIR", "ANGL", "HOR",
    "HEAD", "ATRN", "WARNING", "WARN", "ERROR", "ALARM", "DANGER", "CRITICAL", "LOST", "LOSS", "HOT", "TEMP", "STOP", "MOTOR",
};

bool airy_fc_phrase_warns(const uint16_t *t, int n) {
    for (int i = 0; i < n;) {
        if (blank(t[i])) { i++; continue; }
        int e = i;
        while (e < n && !blank(t[e])) { if (t[e] == '*' || t[e] >= 0x100) return true; e++; }   /* beeper; a severity page */
        for (size_t k = 0; k < sizeof(kWords) / sizeof(kWords[0]); k++) {
            const int wn = (int)strlen(kWords[k]);
            if (is(t + i, e - i, kWords[k])) return true;
            /* "ESC1T34": the word with figures straight after it */
            if (e - i > wn && wn >= 3 && is(t + i, wn, kWords[k]) && t[i + wn] >= '0' && t[i + wn] <= '9') return true;
        }
        i = e;
    }
    return false;
}

static bool same(const airy_fc_label_t *a, const uint16_t *t, int n, int row, int col) {
    return a->len == n && a->row == row && a->col == col && !memcmp(a->cells, t, (size_t)n * sizeof(*t));
}

static bool placeholder(const uint16_t *t, int n) { return is(t, n, "CRAFT_NAME") || is(t, n, "PILOT_NAME"); }

bool airy_fc_label_is(const airy_fc_labels_t *l, const uint16_t *t, int n, int row, int col) {
    if (n <= 0) return false;
    if (placeholder(t, n)) return true;
    if (!l || n > AIRY_FC_LABEL_LEN) return false;
    for (int i = 0; i < AIRY_FC_LABELS; i++) if (l->item[i].proven && same(&l->item[i], t, n, row, col)) return true;
    return false;
}

void airy_fc_labels_lost(airy_fc_labels_t *l) {
    memset(l->item, 0, sizeof(l->item));
    l->began = l->last = 0;
    l->have_timer = l->moving = false;
}

static void learn(airy_fc_labels_t *l, const airy_fc_label_t *a) {
    int at = -1;
    for (int i = 0; i < AIRY_FC_LABELS; i++) {
        if (l->learned[i].len && same(&l->learned[i], a->cells, a->len, a->row, a->col)) return;
        /* one name a place: a renamed craft replaces the old name */
        if (l->learned[i].len && l->learned[i].row == a->row && l->learned[i].col == a->col) { at = i; break; }
        if (!l->learned[i].len && at < 0) at = i;
    }
    if (at < 0) { memmove(&l->learned[0], &l->learned[1], sizeof(l->learned[0]) * (AIRY_FC_LABELS - 1)); at = AIRY_FC_LABELS - 1; }
    l->learned[at] = *a;
    l->dirty = true;
}

void airy_fc_labels_update(airy_fc_labels_t *l, const uint16_t *cells, int rows, int cols,
                           bool disarmed, float timer, uint64_t now) {
    if (!l || !cells || !now) return;
    if (!l->began || now < l->last || now - l->last > 5000) { airy_fc_labels_lost(l); l->began = l->last = now; }
    const uint64_t step = now - l->last > GAP_MS ? GAP_MS : now - l->last;
    l->last = now;
    /* armed: the timer runs; disarmed: said so, or it has stood still for 3 s. */
    int armed = -1;
    if (timer >= 0) {
        if (!l->have_timer) { l->have_timer = true; l->timer = timer; l->timer_at = now; }
        else if (timer != l->timer) { l->moving = timer > l->timer; l->timer = timer; l->timer_at = now; }
        const uint64_t still = now - l->timer_at;             /* it shows whole seconds */
        if (l->moving && still <= 1500) armed = 1;
        else if (still > 3000) { armed = 0; l->moving = false; }
    }
    if (disarmed) armed = 0;

    bool seen[AIRY_FC_LABELS] = {false};
    int warn_row = -1, warn_col = -1;                 /* the warnings element is speaking here */
    for (int pass = 0; pass < 2; pass++)
        for (int r = 0; r < rows; r++) {
            const uint16_t *row = cells + (size_t)r * cols;
            for (int c = 0; c < cols;) {
                if (blank(row[c])) { c++; continue; }
                const int from = c;
                int to = c, letters = 0, others = 0;
                while (c < cols && !blank(row[c])) {
                    while (c < cols && !blank(row[c])) {
                        const uint16_t v = row[c];
                        if (airy_fc_is_text(v)) letters++;
                        else if (!(v >= '0' && v <= '9') && !(v < 0x80 && strchr("_-.!#+&'", (int)v))) others++;
                        c++;
                    }
                    to = c;
                    int g = c;
                    while (g < cols && g - c <= JOIN_GAP && blank(row[g])) g++;
                    if (g - c <= JOIN_GAP) c = g; else break;
                }
                const int n = to - from;
                if (letters < 2) continue;
                const uint16_t *t = row + from;
                if (airy_fc_phrase_warns(t, n)) {
                    const bool state = n <= 8 && (is(t, n, "DISARMED") || is(t, n, "ACRO") || is(t, n, "AIR") || is(t, n, "ANGL") ||
                                                  is(t, n, "HOR") || is(t, n, "HEAD") || is(t, n, "ATRN") || is(t, n, "READY"));
                    if (!state && warn_row < 0) { warn_row = r; warn_col = from; }
                    continue;
                }
                if (pass == 0 || others || n > AIRY_FC_LABEL_LEN || placeholder(t, n)) continue;
                int slot = -1, spare = -1;
                for (int i = 0; i < AIRY_FC_LABELS; i++) {
                    if (l->item[i].len && same(&l->item[i], t, n, r, from)) slot = i;
                    else if (!l->item[i].len && spare < 0) spare = i;
                }
                if (slot < 0) {
                    if (spare < 0) continue;
                    airy_fc_label_t *a = &l->item[slot = spare];
                    memset(a, 0, sizeof(*a));
                    memcpy(a->cells, t, (size_t)n * sizeof(*t));
                    a->len = (uint8_t)n; a->row = (int16_t)r; a->col = (int16_t)from; a->since = now;
                    a->from_start = now - l->began <= AIRY_FC_LABEL_FROM;
                    /* Proven on an earlier flight, same text, same place. */
                    for (int i = 0; i < AIRY_FC_LABELS; i++)
                        if (l->learned[i].len && same(&l->learned[i], t, n, r, from)) a->proven = a->stored = true;
                }
                airy_fc_label_t *a = &l->item[slot];
                seen[slot] = true;
                a->missed = 0;
                if (armed == 1) a->armed_ms += step;
                if (armed == 0) a->disarmed_ms += step;
                if (warn_row >= 0 && (warn_row != r || warn_col != from)) a->beside_ms += step;
                if (!a->proven && a->from_start && now - a->since >= AIRY_FC_LABEL_MS &&
                    ((a->armed_ms >= 2000 && a->disarmed_ms >= 2000) || a->beside_ms >= 2000)) {
                    a->proven = true;
                    if (!a->stored) { a->stored = true; learn(l, a); }
                }
            }
        }
    /* Gone, changed or blinking: a name does none of these. */
    for (int i = 0; i < AIRY_FC_LABELS; i++)
        if (l->item[i].len && !seen[i] && ++l->item[i].missed > 1) memset(&l->item[i], 0, sizeof(l->item[i]));
}

void airy_fc_labels_save(const airy_fc_labels_t *l, char *out, size_t n) {
    size_t p = 0;
    if (!n) return;
    out[0] = 0;
    for (int i = 0; i < AIRY_FC_LABELS; i++) {
        const airy_fc_label_t *a = &l->learned[i];
        char one[16 + 2 * AIRY_FC_LABEL_LEN];
        if (!a->len) continue;
        int k = snprintf(one, sizeof(one), "%d,%d,", a->row, a->col);
        for (int j = 0; j < a->len; j++) k += snprintf(one + k, sizeof(one) - (size_t)k, "%02X", a->cells[j] & 0xFF);
        if (p + (size_t)k + 2 > n) return;
        memcpy(out + p, one, (size_t)k); p += (size_t)k; out[p++] = ';'; out[p] = 0;
    }
}

static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

bool airy_fc_labels_load(airy_fc_labels_t *l, const char *p) {
    airy_fc_label_t got[AIRY_FC_LABELS];
    memset(got, 0, sizeof(got));
    int k = 0;
    while (p && *p) {
        int row, col, used = 0;
        if (k == AIRY_FC_LABELS || sscanf(p, "%2d,%2d,%n", &row, &col, &used) != 2 || !used || row < 0 || col < 0) return false;
        p += used;
        airy_fc_label_t *a = &got[k++];
        while (hex(p[0]) >= 0) {
            const int lo = hex(p[1]);
            if (lo < 0 || a->len == AIRY_FC_LABEL_LEN) return false;
            const uint16_t v = (uint16_t)(hex(p[0]) * 16 + lo);
            if (v < 0x20 || v > 0x7E) return false;
            a->cells[a->len++] = v;
            p += 2;
        }
        if (*p++ != ';' || a->len < 2 || airy_fc_phrase_warns(a->cells, a->len)) return false;
        a->row = (int16_t)row; a->col = (int16_t)col;
    }
    memcpy(l->learned, got, sizeof(got));
    return true;
}
