/* AIRYFIRM V4: what the Canopy costs the BoxPro's CPU (Allwinner V536, 2x
 * Cortex-A7 @ 1.2 GHz, NEON). Built with the firmware's own ARM toolchain and
 * flags, run under qemu-arm with an instruction counter: the work of one
 * operation is count(mode, n) - count(mode, 0), divided by n.
 *
 *   chip_bench MODE N ASPECT          ASPECT: 169 or 43
 *
 *   base0   setup only, no first paint
 *   warm    N repaints of both wings, nothing changed (from the caches)
 *   flight  N repaints of both wings, every figure changing
 *   parse   N reads of a full Betaflight screen
 *   mask    N builds of the mask that blanks Betaflight's telemetry
 *   bind    N bindings (readings -> panels)
 *   frame   N whole Canopy refreshes in flight: parse + bind + both wings
 *   blend   N alpha blends of both wing buffers onto a 32-bit screen
 *           (stand-in for LVGL's own image draw, which is not built here)
 *
 * At exit it prints the peak heap the Canopy code used. Not a unit test. */
#include "core/airy_canopy_bind.h"
#include "core/airy_canopy_hud.h"
#include "core/airy_canopy_motion.h"
#include "core/airy_fc_mask.h"
#include "core/airy_fc_osd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- heap accounting (-Wl,--wrap=malloc,...) ---- */
void *__real_malloc(size_t); void *__real_calloc(size_t, size_t); void *__real_realloc(void *, size_t);
void __real_free(void *);
static size_t heap_now, heap_peak;
typedef struct { size_t n; size_t pad; } hdr_t;
static void *track(hdr_t *h, size_t n) {
    if (!h) return NULL;
    h->n = n; heap_now += n; if (heap_now > heap_peak) heap_peak = heap_now;
    return h + 1;
}
void *__wrap_malloc(size_t n) { return track(__real_malloc(n + sizeof(hdr_t)), n); }
void *__wrap_calloc(size_t a, size_t b) { return track(__real_calloc(1, a * b + sizeof(hdr_t)), a * b); }
void __wrap_free(void *p) { if (!p) return; hdr_t *h = (hdr_t *)p - 1; heap_now -= h->n; __real_free(h); }
void *__wrap_realloc(void *p, size_t n) {
    if (!p) return __wrap_malloc(n);
    hdr_t *h = (hdr_t *)p - 1; const size_t old = h->n;
    hdr_t *q = __real_realloc(h, n + sizeof(hdr_t));
    if (!q) return NULL;
    heap_now -= old; return track(q, n);
}

#define ROWS 18
#define COLS 50
static uint16_t grid[ROWS][COLS];
static void put(int r, int c, const char *s) { for (int i = 0; s[i] && c + i < COLS; i++) grid[r][c + i] = (uint8_t)s[i]; }

/* A full Betaflight 4.5 screen, values moving with i. */
static void screen(int i) {
    char b[24];
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) grid[r][c] = ' ';
    grid[0][1] = 0x92; snprintf(b, sizeof(b), "%d.%d", 15 + i % 2, i % 10); put(0, 2, b); grid[0][2 + strlen(b)] = BF_SYM_VOLT;
    grid[1][1] = 0x92; snprintf(b, sizeof(b), "3.%02d", 50 + i % 40); put(1, 2, b); grid[1][6] = BF_SYM_VOLT;
    snprintf(b, sizeof(b), "%3d.%02d", 10 + i % 70, i % 100); put(2, 1, b); grid[2][7] = BF_SYM_AMP;
    snprintf(b, sizeof(b), "%4d", 100 + i); put(3, 1, b); grid[3][5] = BF_SYM_MAH;
    grid[0][44] = BF_SYM_RSSI; put(0, 45, "98");
    grid[1][44] = BF_SYM_LINK_QUALITY; snprintf(b, sizeof(b), "2:%2d", 60 + i % 39); put(1, 45, b);
    grid[8][1] = BF_SYM_ALTITUDE; put(8, 2, "42.0"); grid[8][6] = BF_SYM_M;
    grid[8][44] = BF_SYM_SPEED; snprintf(b, sizeof(b), "%3d", i % 140); put(8, 45, b); grid[8][48] = BF_SYM_KPH;
    grid[17][1] = BF_SYM_SAT_L; grid[17][2] = BF_SYM_SAT_R; put(17, 3, "12");
    grid[0][22] = BF_SYM_FLY_M; snprintf(b, sizeof(b), "%02d:%02d", (i / 60) % 60, i % 60); put(0, 23, b);
    put(16, 23, "ACRO"); put(17, 42, "R:1:25");
    grid[15][1] = BF_SYM_HOMEFLAG; snprintf(b, sizeof(b), "%d", 100 + i % 800); put(15, 2, b); grid[15][2 + strlen(b)] = BF_SYM_M;
}

static airy_diag_snapshot_t snap;
static airy_metrics_t metrics;
static airy_fc_telem_t fc;

static void refresh(int i, uint64_t now, airy_canopy_panel_t *l, airy_canopy_panel_t *r) {
    screen(i);
    airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", now, now, &fc);
    airy_canopy_bind(&snap, &metrics, &fc, now, l, r);
}

typedef struct { int x, y, w, h; uint32_t *px; } wing_t;
static wing_t wing[2];
static int sw = 1280, ox;

static void paint(int side, const airy_canopy_panel_t *p) {
    airy_canopy_surface_t s = {wing[side].x, wing[side].y, wing[side].w, wing[side].h, wing[side].px};
    airy_canopy_surface_clear(&s);
    airy_canopy_draw_panel(&s, sw, 720, 1.0f, side == 0, p, &airy_canopy_theme_airy);
}

/* The entrance: its two layers, once per way in or out; then one frame of both wings. */
static uint32_t *layer[2][2];
static void layers(int side, const airy_canopy_panel_t *p) {
    for (int k = 0; k < 2; k++) {
        airy_canopy_surface_t s = {wing[side].x, wing[side].y, wing[side].w, wing[side].h, layer[side][k]};
        airy_canopy_surface_clear(&s);
        airy_canopy_draw_layers(&s, sw, 720, 1.0f, side == 0, p, &airy_canopy_theme_airy, k ? AIRY_CANOPY_LAYER_TEXT : AIRY_CANOPY_LAYER_GROUND);
    }
}
static void motion(int side, float at) {
    const wing_t *g = &wing[side];
    airy_canopy_surface_t o = {g->x, g->y, g->w, g->h, g->px}, a = o, b = o;
    a.pixels = layer[side][0]; b.pixels = layer[side][1];
    airy_canopy_motion_frame(&o, &a, &b, side == 0, sw / 2.0f - g->x, 360.0f - g->y, at);
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "frame";
    const int n = argc > 2 ? atoi(argv[2]) : 1;
    const bool r43 = argc > 3 && !strcmp(argv[3], "43");
    sw = r43 ? 960 : 1280; ox = (1280 - sw) / 2;

    memset(&snap, 0, sizeof(snap));
    snap.source = AIRY_SRC_HDZERO; snap.vlq = 7; snap.llock = true; snap.cam_mode = 3; snap.cam_reported = true;
    snap.channel_mhz = 5658; snap.rx_valid[0] = snap.rx_valid[1] = true; snap.rx_rssi[0] = 0x30; snap.vtx_temp_raw = 0x84;
    snap.input_mv = 12400; snap.goggle_temp_decic = 412; snprintf(snap.channel, sizeof(snap.channel), "R1");
    airy_fc_telem_reset(&fc);
    for (int side = 0; side < 2; side++) {
        airy_canopy_wing_region(sw, 720, side == 0, 1.0f, &wing[side].x, &wing[side].y, &wing[side].w, &wing[side].h);
        wing[side].px = calloc((size_t)wing[side].w * wing[side].h, 4);
    }
    for (int i = 0; i < 4; i++) layer[i / 2][i % 2] = calloc((size_t)wing[i / 2].w * wing[i / 2].h, 4);
    airy_canopy_panel_t l, r;
    uint64_t now = 100000;
    refresh(0, now, &l, &r);
    if (strcmp(mode, "base0")) { paint(0, &l); paint(1, &r); }       /* first paint fills the caches */

    layers(0, &l); layers(1, &r);

    static uint32_t fb[720][1280];
    for (int i = 1; i <= n; i++) {
        now += 250;
        if (!strcmp(mode, "warm")) { paint(0, &l); paint(1, &r); }
        else if (!strcmp(mode, "layers")) { layers(0, &l); layers(1, &r); }
        else if (!strcmp(mode, "motion")) { motion(0, 420.0f * i / n); motion(1, 420.0f * i / n); }
        else if (!strcmp(mode, "flight")) { refresh(i, now, &l, &r); paint(0, &l); paint(1, &r); }
        else if (!strcmp(mode, "parse")) { screen(i); airy_fc_osd_parse(&grid[0][0], ROWS, COLS, "BTFL", now, now, &fc); }
        else if (!strcmp(mode, "mask")) {
            static uint8_t hide[ROWS * COLS];
            screen(i); airy_fc_mask_build(&grid[0][0], ROWS, COLS, hide);
        } else if (!strcmp(mode, "bind")) airy_canopy_bind(&snap, &metrics, &fc, now + (uint64_t)i * 37, &l, &r);
        else if (!strcmp(mode, "frame")) { refresh(i, now, &l, &r); paint(0, &l); paint(1, &r); }
        else if (!strcmp(mode, "blend")) {
            for (int side = 0; side < 2; side++) {
                const wing_t *g = &wing[side];
                for (int y = 0; y < g->h; y++) {
                    uint32_t *d = &fb[g->y + y][ox + g->x];
                    const uint32_t *s = g->px + (size_t)y * g->w;
                    for (int x = 0; x < g->w; x++) {
                        const uint32_t a = s[x] >> 24, ia = 255 - a, c = s[x], o = d[x];
                        d[x] = 0xFF000000u | ((((c >> 16 & 255) * a + (o >> 16 & 255) * ia) / 255) << 16) |
                               ((((c >> 8 & 255) * a + (o >> 8 & 255) * ia) / 255) << 8) |
                               (((c & 255) * a + (o & 255) * ia) / 255);
                    }
                }
            }
        }
    }
    printf("chip_bench %s n=%d aspect=%s wings %dx%d + %dx%d (%zu KB of pixels) heap peak %zu KB now %zu KB"
           " quad masks %u\n", mode, n, r43 ? "4:3" : "16:9", wing[0].w, wing[0].h, wing[1].w, wing[1].h,
           ((size_t)wing[0].w * wing[0].h + (size_t)wing[1].w * wing[1].h) * 4 / 1024, heap_peak / 1024, heap_now / 1024,
           airy_canopy_hud_quad_rasterizations());
    return (int)(fb[0][0] & 1);
}
