/* AIRYFIRM V4 stability: what one wing repaint costs, warm and in flight
 * (one figure changing every repaint), -O2 like the firmware. Not a test. */
#include "core/airy_canopy_bind.h"
#include "core/airy_canopy_hud.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

static void bench(const char *name, bool left, int n, void (*vary)(airy_canopy_panel_t *, int)) {
    airy_canopy_panel_t p; airy_diag_snapshot_t s; static airy_metrics_t m; airy_fc_telem_t fc;
    memset(&s, 0, sizeof(s)); s.source = AIRY_SRC_HDZERO; s.vlq = 7; s.llock = true; s.cam_mode = 3; s.cam_reported = true;
    s.channel_mhz = 5658; s.rx_valid[0] = s.rx_valid[1] = true; s.rx_rssi[0] = 0x30; s.vtx_temp_raw = 0x84; s.input_mv = 12400;
    s.goggle_temp_decic = 412;
    airy_fc_telem_reset(&fc); fc.status = 0; fc.fresh = true;
    fc.cell_v = (airy_fc_value_t){true, 3.92f, 1}; fc.amps = (airy_fc_value_t){true, 12.4f, 1};
    fc.speed_kmh = (airy_fc_value_t){true, 58, 1}; fc.lq_pct = (airy_fc_value_t){true, 99, 1};
    fc.fly_s = (airy_fc_value_t){true, 323, 1}; fc.have_mode = true; strcpy(fc.mode, "ACRO");
    fc.dist_m = (airy_fc_value_t){true, 120, 1}; fc.have_vtx_pwr = true; strcpy(fc.vtx_pwr, "25mW");
    airy_canopy_panel_t l, r;
    int x, y, w, h;
    airy_canopy_wing_region(1280, 720, left, 1.0f, &x, &y, &w, &h);
    airy_canopy_surface_t surf = {x, y, w, h, malloc((size_t)w * h * 4)};
    double worst = 0, sum = 0;
    uint32_t *first = malloc((size_t)w * h * 4);
    long differ = 0;
    for (int i = 0; i < n; i++) {
        airy_canopy_bind(&s, &m, &fc, 1000, &l, &r);
        p = left ? l : r;
        if (vary) vary(&p, i);
        memset(surf.pixels, 0, (size_t)w * h * 4);
        const double t0 = now_ms();
        airy_canopy_draw_panel(&surf, 1280, 720, 1.0f, left, &p, &airy_canopy_theme_airy);
        const double d = now_ms() - t0;
        if (i) { sum += d; if (d > worst) worst = d; }   /* the first one fills the caches */
        /* A repaint of the same panel from the caches must be the first one, byte for byte. */
        if (!vary && i == 0) memcpy(first, surf.pixels, (size_t)w * h * 4);
        else if (!vary && memcmp(first, surf.pixels, (size_t)w * h * 4)) differ++;
    }
    if (!vary) printf("  cached repaints identical to the first: %s\n", differ ? "NO" : "yes");
    free(first);
    printf("%-34s %s wing %dx%d: avg %6.2f ms  max %6.2f ms\n", name, left ? "left " : "right", w, h, sum / (n - 1), worst);
    free(surf.pixels);
}
static void amps(airy_canopy_panel_t *p, int i) { snprintf(p->figures[1].value, sizeof(p->figures[1].value), "%d.%d", 10 + i % 70, i % 10); }
static void all(airy_canopy_panel_t *p, int i) {
    snprintf(p->figures[0].value, sizeof(p->figures[0].value), "%d.%02d", 3 + i % 2, i % 100);
    snprintf(p->figures[1].value, sizeof(p->figures[1].value), "%d.%d", 10 + i % 70, i % 10);
    snprintf(p->rows[0].parts[p->rows[0].nparts - 1].text, 40, " \xe2\x80\xa2 %d'%02d\"", i / 60, i % 60);
    p->tracks[0].level = (float)(i % 20) / 20;
}
static void blink(airy_canopy_panel_t *p, int i) { p->rec_dot = i & 1; }
int main(void) {
    bench("unchanged (warm cache)", true, 40, NULL);
    bench("rec dot toggling only", true, 40, blink);
    bench("one figure changing (amps)", true, 60, amps);
    bench("everything changing (flight)", true, 60, all);
    bench("unchanged (warm cache)", false, 40, NULL);
    printf("quad masks rasterized in all: %u\n", airy_canopy_hud_quad_rasterizations());
    airy_canopy_hud_release();
    return 0;
}
