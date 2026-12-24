/* AIRYFIRM V4 phase 5 - see airy_fc_mask.h. */
#include "airy_fc_mask.h"
#include <string.h>

#define JOIN_GAP 2      /* blanks inside one message: "CORE t:  85C" */

static uint16_t fold(uint16_t c) { return c >= 0x100 && c < 0x200 ? c - 0x100 : c; }
static bool letter(uint16_t c) { c = fold(c); return c >= 'A' && c <= 'Z'; }
static bool digit(uint16_t c) { c = fold(c); return c >= '0' && c <= '9'; }
static bool blank(uint16_t c) { return c == 0x20 || c == 0; }

bool airy_fc_is_text(uint16_t c) { return letter(c) || fold(c) == '*'; }

static bool token_is(const uint16_t *t, int n, const char *w) {
    if ((int)strlen(w) != n) return false;
    for (int i = 0; i < n; i++) if (t[i] != (uint8_t)w[i]) return false;
    return true;
}

/* The modes the Canopy's flight row shows. Not "!FS!" nor "RESC". */
static int mode_index(const uint16_t *t, int n) {
    static const char *const modes[] = {"ACRO", "AIR", "ANGL", "HOR", "HEAD", "ATRN"};
    for (int k = 0; k < (int)(sizeof(modes) / sizeof(modes[0])); k++)
        if (token_is(t, n, modes[k])) return k;
    return -1;
}

/* osdElementVtxChannel: "R:1:25", "F:4:MAX:P"; "-:-:-:L" has one letter. */
static bool vtx_element(const uint16_t *t, int n) {
    if (n < 5 || !letter(t[0]) || t[1] != ':') return false;
    int q = 2, d = 0;
    while (q < n && digit(t[q]) && d < 2) { q++; d++; }
    if (!d || q >= n || t[q] != ':') return false;
    q++;
    int k = 0;
    while (q < n && t[q] != ':' && k < 3) { q++; k++; }      /* VTX_TABLE_POWER_LABEL_LENGTH */
    return k && (q == n || (q + 2 == n && t[q] == ':' && (t[q + 1] == 'P' || t[q + 1] == 'D')));
}

void airy_fc_mask_build(const uint16_t *cells, int rows, int cols, uint8_t *hide) {
    airy_fc_mask_build_named(cells, rows, cols, NULL, hide);
}

void airy_fc_mask_build_named(const uint16_t *cells, int rows, int cols, const airy_fc_labels_t *names, uint8_t *hide) {
    if (!cells || !hide || rows <= 0 || cols <= 0) return;
    memset(hide, 1, (size_t)rows * cols);
    /* Two different flight modes on one screen: the Canopy shows neither
     * reliably, so neither is blanked. */
    int seen = -1; bool modes_differ = false;
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols;) {
            const uint16_t *row = cells + (size_t)r * cols;
            if (blank(row[c])) { c++; continue; }
            int e = c;
            while (e < cols && !blank(row[e])) e++;
            const int m = mode_index(row + c, e - c);
            if (m >= 0) { if (seen >= 0 && seen != m) modes_differ = true; seen = m; }
            c = e;
        }
    for (int r = 0; r < rows; r++) {
        const uint16_t *row = cells + (size_t)r * cols;
        uint8_t *h = hide + (size_t)r * cols;
        /* Phrases: tokens at most JOIN_GAP blanks apart. One message token
         * keeps its whole phrase: "ESC 1R 2T", "ARM IN 0.4". */
        for (int c = 0; c < cols;) {
            if (blank(row[c])) { c++; continue; }
            const int from = c;
            int to = c;
            bool message = false;
            while (c < cols && !blank(row[c])) {
                int e = c, text = 0;
                while (e < cols && !blank(row[e])) { if (airy_fc_is_text(row[e])) text += fold(row[e]) == '*' ? 2 : 1; e++; }
                const bool known = token_is(row + c, e - c, "DISARMED") || vtx_element(row + c, e - c) ||
                                   (mode_index(row + c, e - c) >= 0 && !modes_differ);
                if (text >= 2 && !known) message = true;
                to = e;
                int g = e;
                while (g < cols && g - e <= JOIN_GAP && blank(row[g])) g++;
                c = g - e <= JOIN_GAP ? g : e;      /* the next token of the phrase, or a blank */
            }
            if (message && !airy_fc_label_is(names, row + from, to - from, r, from)) memset(h + from, 0, (size_t)(to - from));
        }
    }
}
