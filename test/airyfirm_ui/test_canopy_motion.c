/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy - the wings' entrance (core/airy_canopy_motion.h), both ratios
 * and both sides: it begins with nothing, ends as exactly the wing the normal
 * renderer draws, comes from the picture's edge, grows only, and never puts a
 * pixel near the FPGA's key grey or outside the wing's own place. */
#include "core/airy_canopy_hud.h"
#include "core/airy_canopy_motion.h"
#include "core/airy_canopy_projection.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int far(uint32_t a, uint32_t b) {
    int d = 0;
    for (int s = 0; s <= 16; s += 8) { const int x = abs((int)((a >> s) & 255) - (int)((b >> s) & 255)); if (x > d) d = x; }
    return d;
}
static void one(int W, int H, bool left) {
    airy_canopy_panel_t p;
    airy_canopy_panel_init(&p);
    p.figures[0].shown = p.figures[0].known = true; strcpy(p.figures[0].value, "4.06"); strcpy(p.figures[0].unit, "V");
    p.tracks[0].shown = true; strcpy(p.tracks[0].label, "CELL"); p.tracks[0].level = .8f; p.tracks[0].segments = AIRY_CANOPY_SEGS_MAIN;
    p.rows[0].shown = true; p.rows[0].icon = AIRY_CANOPY_ICON_DRONE; p.rows[0].nparts = 1; strcpy(p.rows[0].parts[0].text, "ACRO");
    p.recording = left; p.rec_dot = true; strcpy(p.state, left ? "DISARMED" : "NO LOCK");
    const int w = W * 2 / 5, h = H / 2, x = left ? 0 : W - w, y = H - h;
    const size_t n = (size_t)w * h;
    uint32_t *px[4];
    for (int i = 0; i < 4; i++) assert((px[i] = calloc(n, 4)));
    airy_canopy_surface_t want = {x, y, w, h, px[0]}, g = want, t = want, o = want;
    g.pixels = px[1]; t.pixels = px[2]; o.pixels = px[3];
    airy_canopy_draw_panel(&want, W, H, 1, left, &p, &airy_canopy_theme_airy);
    airy_canopy_draw_layers(&g, W, H, 1, left, &p, &airy_canopy_theme_airy, AIRY_CANOPY_LAYER_GROUND);
    airy_canopy_draw_layers(&t, W, H, 1, left, &p, &airy_canopy_theme_airy, AIRY_CANOPY_LAYER_TEXT);
    size_t before = 0, full = 0;
    for (size_t i = 0; i < n; i++) full += want.pixels[i] != 0;
    assert(full > n / 20);
    for (int at = 0; at <= AIRY_CANOPY_IN_MS; at += 5) {
        memset(o.pixels, 0x55, n * 4);          /* whatever the last frame left is gone */
        airy_canopy_motion_frame(&o, &g, &t, left, W / 2.0f - x, H / 2.0f - y, (float)at);
        size_t ink = 0;
        for (size_t i = 0; i < n; i++) if (o.pixels[i]) {
            ink++;
            assert(o.pixels[i] >> 24 == 255 && far(o.pixels[i], 0x7F7F7F) >= AIRY_CANOPY_KEY_CLEAR);
        }
        if (!at) assert(ink == 0);
        assert(ink + full / 50 >= before);      /* the state word moves over the edge of the ground */
        before = ink;
    }
    size_t off = 0, bad = 0;
    for (size_t i = 0; i < n; i++) { const int d = far(o.pixels[i], want.pixels[i]); off += d > 24; bad += (o.pixels[i] != 0) != (want.pixels[i] != 0); }
    printf("%dx%d %s: arrives as the finished wing, %zu of %zu pixels differ, %zu outside it\n", W, H, left ? "left " : "right", off, full, bad);
    assert(off * 100 < full && bad * 100 < full);
    /* A different size is refused, not read past. */
    airy_canopy_surface_t small = t; small.width--;
    memset(o.pixels, 0, n * 4);
    airy_canopy_motion_frame(&o, &g, &small, left, 0, 0, 200);
    for (size_t i = 0; i < n; i++) assert(!o.pixels[i]);
    for (int i = 0; i < 4; i++) free(px[i]);
}
/* Every word Betaflight's warnings and the pack can put on the rail, beside REC
 * and behind the longest reading: nothing of it ends at the surface's edge. */
static void words(int W, int H, bool rec) {
    static const char *const word[] = {"DISARMED", "FAILSAFE", "RX LOSS", "LAND NOW", "LOW BATT", "CRASH FLIP", "RSSI LOW", "RSNR LOW",
        "RC LINK LOW", "CPU OVERLOAD", "BATT NOT FULL", "OVER CAP", "RESCUE N/A", "RESCUE OFF", "HEADFREE", "RC SMOOTHING"};
    int x, y, w, h, cut = 0;
    airy_canopy_wing_region(W, H, true, 1, &x, &y, &w, &h);
    uint32_t *px = malloc((size_t)W * h * 4);
    assert(px);
    for (unsigned i = 0; i < sizeof(word) / sizeof(word[0]); i++) {
        airy_canopy_panel_t p;
        airy_canopy_panel_init(&p);
        p.figures[0].shown = p.figures[0].known = p.figures[1].shown = p.figures[1].known = true;
        strcpy(p.figures[0].value, "4.06"); strcpy(p.figures[0].unit, "V");
        strcpy(p.figures[1].value, "128.8"); strcpy(p.figures[1].unit, "A");
        p.recording = p.rec_dot = rec; strcpy(p.state, word[i]);
        memset(px, 0, (size_t)W * h * 4);
        airy_canopy_surface_t s = {0, y, W, h, px};     /* the whole width: what the wing's own surface would lose */
        airy_canopy_draw_panel(&s, W, H, 1, true, &p, &airy_canopy_theme_airy);
        int lost = 0;
        for (int j = 0; j < h; j++) for (int k = w; k < W; k++) lost += px[j * W + k] != 0;
        if (lost) { printf("%dx%d%s '%s': %d pixels cut\n", W, H, rec ? " REC" : "", word[i], lost); cut++; }
    }
    free(px);
    assert(!cut);
}

int main(void) {
    for (int rec = 0; rec < 2; rec++) { words(960, 720, rec); words(1280, 720, rec); }
    puts("no word on the rail is cut: PASS");
    for (int left = 0; left < 2; left++) { one(960, 720, left); one(1280, 720, left); one(1440, 1080, left); }
    airy_canopy_hud_release();
    puts("Canopy entrance: PASS");
    return 0;
}
