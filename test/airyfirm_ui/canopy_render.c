/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy - host render of both wings with SYNTHETIC values, for
 * visual comparison with kestrel-gnd's own render (kestrel-ui-shot,
 * canopy_rec_disarmed: 3.92 V, 12.4 A, DISARMED, REC, 5839 MHz).
 * Writes a 1280x720 RGBA PAM: the HUD over transparency.
 *
 * usage: canopy_render OUT.pam [left|right|both] [width height]
 */
#include "core/airy_canopy_hud.h"
#include "core/airy_canopy_motion.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void part(airy_canopy_row_t *r, int kind, const char *text, int icon_or_alert, int gap) {
    airy_canopy_part_t *p = &r->parts[r->nparts++];
    p->kind = (uint8_t)kind; p->gap = (uint8_t)gap;
    p->icon = kind == AIRY_CANOPY_PART_ICON ? (uint8_t)icon_or_alert : 0;
    p->alert = kind == AIRY_CANOPY_PART_TEXT ? (uint8_t)icon_or_alert : 0;
    snprintf(p->text, sizeof(p->text), "%s", text);
}

/* fpvOS's own first theme (ui/hud_theme.cpp "KESTREL"), for a like-for-like
 * comparison with kestrel-ui-shot: geometry only, the palette taken away. */
static const airy_canopy_theme_t theme_kestrel = {
    0xFFFFFF, 0xB3FF00 /* accent */, 0x00E6FF /* data */, 0x062033, 0x8C9EB3, 0xFFB826, 0xFF4D40};

/* The fixture kestrel-ui-shot draws for canopy_rec_disarmed. */
void canopy_fixture(airy_canopy_panel_t *l, airy_canopy_panel_t *r) {
    airy_canopy_panel_init(l);
    airy_canopy_panel_init(r);
    /* LEFT: the aircraft. */
    l->figures[0] = (airy_canopy_figure_t){true, true, "3.92", "V", 0, false, false};
    l->figures[1] = (airy_canopy_figure_t){true, true, "12.4", "A", 0, false, false};
    snprintf(l->state, sizeof(l->state), "DISARMED");
    l->recording = true; l->rec_dot = true;
    l->tracks[0] = (airy_canopy_track_t){true, "CELL", (3.92f - 3.30f) / 0.90f, 20, false, 0, 0, false, false};
    l->tracks[1] = (airy_canopy_track_t){true, "SAG", 0.0f, 20, true, 0, 0, false, false};
    l->rows[0].shown = true; l->rows[0].icon = AIRY_CANOPY_ICON_DRONE;
    part(&l->rows[0], AIRY_CANOPY_PART_BULLET, "\xe2\x80\xa2", 0, 10);
    part(&l->rows[0], AIRY_CANOPY_PART_ICON, "", AIRY_CANOPY_ICON_DISTANCE, 10);
    part(&l->rows[0], AIRY_CANOPY_PART_TEXT, "1.23km", 0, 10);
    l->rows[1].shown = true; l->rows[1].icon = AIRY_CANOPY_ICON_GOGGLES;
    part(&l->rows[1], AIRY_CANOPY_PART_TEXT, "41C", 0, 0);
    /* RIGHT: the links. */
    r->figures[0] = (airy_canopy_figure_t){true, false, "--", "", 0, false, true};
    r->figures[1] = (airy_canopy_figure_t){true, true, "1234", "m", 0, false, false};
    r->tracks[0] = (airy_canopy_track_t){true, "RC --", 0.0f, 20, false, 0, 0, false, false};
    r->tracks[1] = (airy_canopy_track_t){true, "VIDEO", 9.0f / 12.0f, 12, true, 0, 0, false, false};
    r->rows[0].shown = true; r->rows[0].icon = AIRY_CANOPY_ICON_DRONE;
    part(&r->rows[0], AIRY_CANOPY_PART_TEXT, "VTX 5839@20MHz \xe2\x80\xa2 100mW (A) \xe2\x80\xa2 ", 0, 0);
    part(&r->rows[0], AIRY_CANOPY_PART_TEXT, "88C", 2, 0);
    r->rows[1].shown = true; r->rows[1].icon = AIRY_CANOPY_ICON_GOGGLES;
    part(&r->rows[1], AIRY_CANOPY_PART_TEXT, "-- \xe2\x80\xa2 -- \xe2\x80\xa2 1080p60", 0, 0);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s OUT.pam [left|right|both] [w h]\n", argv[0]); return 2; }
    const char *which = argc > 2 ? argv[2] : "both";
    const char *theme_name = getenv("CANOPY_THEME");
    const bool kestrel = theme_name && !strcmp(theme_name, "kestrel");
    const int W = argc > 4 ? atoi(argv[3]) : 1280, H = argc > 4 ? atoi(argv[4]) : 720;
    uint32_t *screen = calloc((size_t)W * H, 4);
    if (!screen) return 1;
    airy_canopy_panel_t l, r;
    canopy_fixture(&l, &r);
    if (getenv("CANOPY_AT")) {      /* what the BoxPro's wings say, not kestrel's fixture */
        snprintf(l.rows[0].parts[2].text, sizeof(l.rows[0].parts[2].text), "ACRO"); l.rows[0].parts[0] = l.rows[0].parts[2]; l.rows[0].nparts = 1;
        r.figures[0] = (airy_canopy_figure_t){true, true, "2:15", "", 0, false, false};
        r.figures[1] = (airy_canopy_figure_t){true, true, "214", "mAh", 0, false, false};
        r.tracks[0] = (airy_canopy_track_t){true, "RC LQ", 0.98f, 20, false, 0, 0, false, false};
        r.tracks[1] = (airy_canopy_track_t){true, "DLQ", 7.0f / 8.0f, 12, true, 0, 0, false, false};
        r.rows[0].nparts = r.rows[1].nparts = 0;
        part(&r.rows[0], AIRY_CANOPY_PART_TEXT, "R1 5658MHz \xe2\x80\xa2 PWR 25 \xe2\x80\xa2 T4/8", 0, 0);
        part(&r.rows[1], AIRY_CANOPY_PART_TEXT, "540p90", 0, 0);
    }
    for (int side = 0; side < 2; side++) {
        const bool left = side == 0;
        if (strcmp(which, "both") && strcmp(which, left ? "left" : "right")) continue;
        int x, y, w, h;
        airy_canopy_wing_region(W, H, left, 1.0f, &x, &y, &w, &h);
        airy_canopy_surface_t s = {x, y, w, h, calloc((size_t)w * h, 4)};
        if (!s.pixels) return 1;
        const airy_canopy_theme_t *th = kestrel ? &theme_kestrel : &airy_canopy_theme_airy;
        airy_canopy_draw_panel(&s, W, H, 1.0f, left, left ? &l : &r, th);
        if (getenv("CANOPY_AT")) {      /* a frame of the entrance, at this many ms */
            airy_canopy_surface_t g = s, t = s;
            g.pixels = calloc((size_t)w * h, 4); t.pixels = calloc((size_t)w * h, 4);
            if (!g.pixels || !t.pixels) return 1;
            airy_canopy_draw_layers(&g, W, H, 1.0f, left, left ? &l : &r, th, AIRY_CANOPY_LAYER_GROUND);
            airy_canopy_draw_layers(&t, W, H, 1.0f, left, left ? &l : &r, th, AIRY_CANOPY_LAYER_TEXT);
            airy_canopy_motion_frame(&s, &g, &t, left, W / 2.0f - x, H / 2.0f - y, (float)atoi(getenv("CANOPY_AT")));
            free(g.pixels); free(t.pixels);
        }
        for (int j = 0; j < h; j++) memcpy(&screen[(size_t)(y + j) * W + x], &s.pixels[(size_t)j * w], (size_t)w * 4);
        fprintf(stderr, "%s wing region %d,%d %dx%d\n", left ? "left" : "right", x, y, w, h);
        free(s.pixels);
    }
    FILE *f = fopen(argv[1], "wb");
    if (!f) return 1;
    fprintf(f, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", W, H);
    for (size_t i = 0; i < (size_t)W * H; i++) {
        const uint32_t p = screen[i];
        const unsigned char px[4] = {(unsigned char)(p >> 16), (unsigned char)(p >> 8), (unsigned char)p, (unsigned char)(p >> 24)};
        fwrite(px, 1, 4, f);
    }
    fclose(f);
    airy_canopy_hud_release();
    free(screen);
    return 0;
}
