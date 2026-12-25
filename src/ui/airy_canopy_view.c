/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy HUD - LVGL glue for the ported kestrel-gnd Canopy renderer.
 */
#include "ui/airy_canopy_view.h"
#include "core/airy_canopy_motion.h"
#include "core/airy_metrics.h"
#include <log/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

_Static_assert(LV_COLOR_DEPTH == 32, "the Canopy canvas is ARGB8888 (lv_color32_t)");
_Static_assert(sizeof(lv_color_t) == sizeof(uint32_t), "lv_color_t must be one 32-bit pixel");

typedef struct {
    lv_obj_t *canvas;
    uint32_t *pixels;
    int x, y, w, h;          /* the canvas, layer coordinates */
    int screen_w, screen_h;  /* the picture the wing is projected for */
    int offset_x;            /* where that picture starts on the layer */
    float scale;
    bool drawn;
    airy_canopy_panel_t last;
    enum { WING_OFF, WING_IN, WING_ON, WING_OUT } phase;
    uint64_t began;          /* of WING_IN / WING_OUT; 0: at the next turn, when both wings are drawn */
    float from;              /* where on the entrance (ms) it was when it turned round */
    uint32_t *ground, *text; /* its two layers, while it moves */
} wing_t;

static lv_obj_t *parents[2];
static int layer_w[2], layer_h[2];
static wing_t wings[2][2];   /* [layer][0 left, 1 right] */
static uint32_t renders;

void airy_canopy_view_init(lv_obj_t *layer_hd, int hd_w, int hd_h,
                           lv_obj_t *layer_fhd, int fhd_w, int fhd_h) {
    parents[0] = layer_hd; parents[1] = layer_fhd;
    layer_w[0] = hd_w; layer_h[0] = hd_h;
    layer_w[1] = fhd_w; layer_h[1] = fhd_h;
}

static void layers_free(wing_t *w) {
    free(w->ground); free(w->text);
    w->ground = w->text = NULL;
}
static void drop(wing_t *w) {
    layers_free(w);
    w->phase = WING_OFF;
    if (w->canvas && !lv_obj_has_flag(w->canvas, LV_OBJ_FLAG_HIDDEN))
        lv_obj_add_flag(w->canvas, LV_OBJ_FLAG_HIDDEN);
}
static void reveal(wing_t *w) {
    if (lv_obj_has_flag(w->canvas, LV_OBJ_FLAG_HIDDEN)) lv_obj_clear_flag(w->canvas, LV_OBJ_FLAG_HIDDEN);
}
/* The two layers of the wing as w->last. No memory: it simply appears. */
static bool layers_draw(wing_t *w, bool left) {
    if (w->ground && w->text) return true;
    layers_free(w);
    w->ground = calloc((size_t)w->w * w->h, sizeof(uint32_t));
    w->text = calloc((size_t)w->w * w->h, sizeof(uint32_t));
    if (!w->ground || !w->text) { layers_free(w); return false; }
    airy_canopy_surface_t g = {w->x - w->offset_x, w->y, w->w, w->h, w->ground}, t = g;
    t.pixels = w->text;
    airy_canopy_draw_layers(&g, w->screen_w, w->screen_h, w->scale, left, &w->last, &airy_canopy_theme_airy, AIRY_CANOPY_LAYER_GROUND);
    airy_canopy_draw_layers(&t, w->screen_w, w->screen_h, w->scale, left, &w->last, &airy_canopy_theme_airy, AIRY_CANOPY_LAYER_TEXT);
    return true;
}
/* How far along the entrance the wing is now, in ms; leaving runs it backwards. */
static float along(const wing_t *w, uint64_t now) {
    const float t = w->began && now > w->began ? (float)(now - w->began) : 0;
    const float at = w->phase == WING_OUT ? w->from - t * AIRY_CANOPY_IN_MS / AIRY_CANOPY_OUT_MS : w->from + t;
    return at < 0 ? 0 : at > AIRY_CANOPY_IN_MS ? AIRY_CANOPY_IN_MS : at;
}
static void frame(wing_t *w, bool left, float at) {
    airy_canopy_surface_t o = {w->x - w->offset_x, w->y, w->w, w->h, w->pixels}, g = o, t = o;
    g.pixels = w->ground; t.pixels = w->text;
    airy_canopy_motion_frame(&o, &g, &t, left, w->screen_w / 2.0f - o.x, w->screen_h / 2.0f - o.y, at);
    lv_obj_invalidate(w->canvas);
}

bool airy_canopy_view_tick(void) {
    bool arrived = false;
    const uint64_t now = airy_mono_ms();
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            wing_t *w = &wings[i][j];
            if (w->phase != WING_IN && w->phase != WING_OUT) continue;
#ifdef EMULATOR_BUILD
            struct timespec a, b;
            clock_gettime(CLOCK_MONOTONIC, &a);
#endif
            if (!w->began) w->began = now;
            const float at = along(w, now);
            if (w->phase == WING_OUT && at <= 0) { drop(w); continue; }
            frame(w, j == 0, at);
            if (w->phase == WING_IN && at >= AIRY_CANOPY_IN_MS) {
                layers_free(w);
                w->phase = WING_ON;
                w->drawn = false;      /* the next refresh paints it with the readings of now */
                arrived = true;
            }
#ifdef EMULATOR_BUILD
            clock_gettime(CLOCK_MONOTONIC, &b);
            extern FILE *airy_emu_trace;
            if (airy_emu_trace) fprintf(airy_emu_trace, "A %llu %d %.0f %.2f\n", (unsigned long long)now, i * 2 + j, at,
                                        (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6);
#endif
        }
    return arrived;
}

void airy_canopy_view_hide_wing(int layer, bool left) {
    if (layer < 0 || layer > 1) return;
    drop(&wings[layer][left ? 0 : 1]);
}

void airy_canopy_view_drop(void) {
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) drop(&wings[i][j]);
}

void airy_canopy_view_hide(void) {
    const uint64_t now = airy_mono_ms();
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            wing_t *w = &wings[i][j];
            if (w->phase != WING_ON && w->phase != WING_IN) continue;
            const float at = w->phase == WING_ON ? AIRY_CANOPY_IN_MS : along(w, now);
            if (!layers_draw(w, j == 0)) { drop(w); continue; }
            w->phase = WING_OUT; w->began = 0; w->from = at;
        }
}

/* (Re)creates the canvas for a picture of sw x sh starting at layer x ox. */
static bool place(wing_t *w, lv_obj_t *parent, bool left, int sw, int sh, int ox, float scale) {
    int x, y, cw, ch;
    airy_canopy_wing_region(sw, sh, left, scale, &x, &y, &cw, &ch);
    x += ox;
    if (w->canvas && w->x == x && w->y == y && w->w == cw && w->h == ch &&
        w->screen_w == sw && w->screen_h == sh && w->offset_x == ox && w->scale == scale)
        return true;
    if (cw <= 0 || ch <= 0 || cw > 2048 || ch > 2048) return false;
    uint32_t *fresh = calloc((size_t)cw * ch, sizeof(uint32_t));
    if (!fresh) {
        LOGE("AIRY Canopy: no memory for a %dx%d wing", cw, ch);
        return false;
    }
    if (!w->canvas) {
        w->canvas = lv_canvas_create(parent);
        lv_obj_clear_flag(w->canvas, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    }
    lv_canvas_set_buffer(w->canvas, fresh, cw, ch, LV_IMG_CF_TRUE_COLOR_ALPHA);
    layers_free(w);                    /* other size: if it was on the move, it is there now */
    if (w->phase == WING_IN) w->phase = WING_ON;
    free(w->pixels);
    w->pixels = fresh;
    w->x = x; w->y = y; w->w = cw; w->h = ch;
    w->screen_w = sw; w->screen_h = sh; w->offset_x = ox; w->scale = scale;
    w->drawn = false;
    lv_obj_set_pos(w->canvas, x, y);
    return true;
}

static void paint(wing_t *w, bool left, const airy_canopy_panel_t *panel, uint8_t opacity) {
    /* The editor's opacity is the ground's darkness. As the image's opacity it
     * would mix the whole wing, text too, with the key grey: there is no alpha
     * behind it on the goggle. */
    static airy_canopy_panel_t shaded;
    shaded = *panel;
    shaded.shade *= opacity / 255.0f;
    const airy_canopy_panel_t *p = &shaded;
    if (w->phase == WING_OFF || w->phase == WING_OUT) {
        const uint64_t now = airy_mono_ms();
        const float at = w->phase == WING_OUT ? along(w, now) : 0;
        layers_free(w);
        w->last = *p;
        if (layers_draw(w, left)) {
            w->phase = WING_IN; w->began = 0; w->from = at;
            frame(w, left, at);
            reveal(w);
            return;
        }
        w->phase = WING_ON; w->drawn = false;
    }
    if (w->phase == WING_IN) return;   /* on its way with the readings it set off with */
    if (!w->drawn || memcmp(&w->last, p, sizeof(*p))) {
        /* The surface is in the projected picture's coordinates. */
        airy_canopy_surface_t s = {w->x - w->offset_x, w->y, w->w, w->h, w->pixels};
        airy_canopy_surface_clear(&s);
        airy_canopy_draw_panel(&s, w->screen_w, w->screen_h, w->scale, left, p, &airy_canopy_theme_airy);
        w->last = *p;
        w->drawn = true;
        renders++;
        lv_obj_invalidate(w->canvas);
    }
    reveal(w);
}

void airy_canopy_view_show(int layer, bool ratio43,
                           const airy_canopy_panel_t *left, bool show_left,
                           const airy_canopy_panel_t *right, bool show_right,
                           float scale, uint8_t opacity_left, uint8_t opacity_right) {
    if (layer < 0 || layer > 1 || !parents[layer]) return;
    for (int j = 0; j < 2; j++) drop(&wings[1 - layer][j]);
    const int lw = layer_w[layer], lh = layer_h[layer];
    /* 4:3: the picture is the centred 4:3 part of the layer; the wings are
     * anchored to its edges, not the black bars'. */
    const int sw = ratio43 ? lh * 4 / 3 : lw, ox = (lw - sw) / 2;
    if (scale < 0.5f) scale = 0.5f;
    if (scale > 1.6f) scale = 1.6f;
    for (int j = 0; j < 2; j++) {
        wing_t *w = &wings[layer][j];
        const bool is_left = j == 0;
        const bool show = is_left ? show_left : show_right;
        const airy_canopy_panel_t *p = is_left ? left : right;
        if (!show || !p || !place(w, parents[layer], is_left, sw, lh, ox, scale)) { drop(w); continue; }
        paint(w, is_left, p, is_left ? opacity_left : opacity_right);
    }
}

bool airy_canopy_view_wing(int layer, bool left, int *x, int *y, int *w, int *h,
                           const uint32_t **pixels) {
    if (layer < 0 || layer > 1) return false;
    const wing_t *g = &wings[layer][left ? 0 : 1];
    if (!g->canvas || (g->phase != WING_ON && g->phase != WING_IN) || lv_obj_has_flag(g->canvas, LV_OBJ_FLAG_HIDDEN)) return false;
    *x = g->x; *y = g->y; *w = g->w; *h = g->h; *pixels = g->pixels;
    return true;
}

bool airy_canopy_view_settled(int layer, bool left) {
    return layer >= 0 && layer <= 1 && wings[layer][left ? 0 : 1].phase == WING_ON;
}

uint32_t airy_canopy_view_renders(void) { return renders; }
