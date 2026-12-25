/* SPDX-License-Identifier: GPL-3.0-only
 *
 * C port of HudView::panel / HudView::track (ui_lvgl/hud_view.cpp),
 * PerspectiveText::panel (ui_lvgl/perspective_text.cpp) and
 * canopy_wing_region (ui_lvgl/canopy_wedge.hpp), gehee/kestrel-gnd
 * (branch next, commit 8df3167), GPL-3.0. Comments marked "upstream" quote
 * the reasoning of the original; numbers are the original's.
 */
#include "airy_canopy_hud.h"
#include "airy_canopy_font.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const airy_canopy_theme_t airy_canopy_theme_airy = {
    .text = 0xFFFFFF,
    .accent = 0xE52535,
    .data = 0xFFFFFF,
    .ground = 0x08090C,
    .quiet = 0xA9B4BD,
    .warn = 0xFFB826,
    .crit = 0xFF4D40,
};

/* ui/canopy.hpp: the state word at rest, the alert colours, fixed on every theme. */
static const float kRestRgb[3] = {0.663f, 0.706f, 0.741f};
static const float kAlertAmber[3] = {1.0f, 0.72f, 0.15f};
static const float kAlertRed[3] = {1.0f, 0.30f, 0.25f};

typedef struct { float r, g, b; } rgbf_t;

static rgbf_t rgb_of(uint32_t c) {
    return (rgbf_t){((c >> 16) & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f, (c & 0xFF) / 255.0f};
}
static rgbf_t rgb3(const float *v) { return (rgbf_t){v[0], v[1], v[2]}; }
static rgbf_t darken(rgbf_t c, float k) { return (rgbf_t){c.r * k, c.g * k, c.b * k}; }
static uint32_t pack(rgbf_t c) {
    int r = (int)lroundf(c.r * 255), g = (int)lroundf(c.g * 255), b = (int)lroundf(c.b * 255);
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

void airy_canopy_panel_init(airy_canopy_panel_t *p) {
    memset(p, 0, sizeof(*p));
    p->visible = true;
    p->dim = p->block = p->shade = p->rule = p->rail_dim = p->state_opacity = 1.0f;
    p->arm_front = -AIRY_CANOPY_BLEED;   /* canopy::arm_front(disarmed, wipe done) */
    for (int i = 0; i < AIRY_CANOPY_TRACKS; i++) p->tracks[i].segments = AIRY_CANOPY_SEGS_MAIN;
}

void airy_canopy_wing_region(int w, int h, bool left, float s, int *ox, int *oy, int *ow, int *oh) {
    const float reach = 320.0f;
    float x1 = (float)w, y1 = (float)h, x2 = 0;
    const float mxs[4] = {-AIRY_CANOPY_BLEED, 0.0f, 150.0f, reach};
    const float mys[2] = {400.0f, 620.0f};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 2; j++) {
            const airy_canopy_point_t p = airy_canopy_project(w, h, left, mxs[i], mys[j], s);
            if (p.x < x1) x1 = p.x;
            if (p.x > x2) x2 = p.x;
            if (p.y < y1) y1 = p.y;
        }
    const int margin = h / 135 > 4 ? h / 135 : 4;
    int top = (int)floorf(y1) - margin;
    top = top < 0 ? 0 : top > h - 1 ? h - 1 : top;
    int a, b;
    if (left) {
        a = 0;
        b = (int)ceilf(x2) + margin;
        b = b < 1 ? 1 : b > w / 2 ? w / 2 : b;
    } else {
        a = (int)floorf(x1) - margin;
        a = a < w / 2 ? w / 2 : a > w - 1 ? w - 1 : a;
        b = w;
    }
    *ox = a; *oy = top; *ow = b - a; *oh = h - top;
}

/* The drawing context of one wing. */
typedef struct {
    airy_canopy_surface_t *s;
    int w, h;
    float scale;
    bool left;
    airy_canopy_frame_t frame;
    int cx1, cy1, cx2, cy2;   /* the surface, in screen coordinates */
    bool no_text;             /* the ground layer: lay the words out, do not draw them */
} ctx_t;

/* PerspectiveText::design_advance: in mockup columns at this scale. */
static float design_advance(const ctx_t *c, const char *text, float size) {
    return airy_canopy_font_advance(text) * size * c->scale /
           (AIRY_CANOPY_CELL_HEIGHT * c->frame.UX);
}

/* Warped text, kept as PerspectiveText keeps it: by its words and where
 * they land, so a label that has not changed is not drawn again. */
#define TEXT_CACHE 64
typedef struct {
    char text[48];
    airy_canopy_quad_t quad;
    int clip[4];
    uint32_t used;
    airy_canopy_a8_t mask;
} text_entry_t;
static text_entry_t text_cache[TEXT_CACHE];
static uint32_t text_clock;
static uint32_t text_rasterizations;

static const airy_canopy_a8_t *warped_text(const ctx_t *c, const char *text, const airy_canopy_quad_t *q, int bw,
                                           const uint8_t **flat_out) {
    (void)flat_out;
    const bool cacheable = strlen(text) < sizeof(text_cache[0].text);
    text_entry_t *victim = &text_cache[0];
    for (int i = 0; cacheable && i < TEXT_CACHE; i++) {
        text_entry_t *e = &text_cache[i];
        if (e->used && !strcmp(e->text, text) && !memcmp(&e->quad, q, sizeof(*q)) &&
            e->clip[0] == c->cx1 && e->clip[1] == c->cy1 && e->clip[2] == c->cx2 && e->clip[3] == c->cy2) {
            e->used = ++text_clock;
            return &e->mask;
        }
        if (e->used < victim->used) victim = e;
    }
    int w = 0, h = 0;
    uint8_t *flat = airy_canopy_font_rasterize(text, &w, &h);
    if (!flat || w != bw) { free(flat); return NULL; }
    airy_canopy_a8_t m;
    const bool ok = airy_canopy_warp_alpha(flat, w, h, q, c->cx1, c->cy1, c->cx2, c->cy2, &m);
    free(flat);
    text_rasterizations++;
    if (!ok) { airy_canopy_a8_free(&m); return NULL; }
    if (!cacheable) {                       /* drawn once, by the caller */
        static airy_canopy_a8_t once;
        airy_canopy_a8_free(&once);
        once = m;
        return &once;
    }
    airy_canopy_a8_free(&victim->mask);
    snprintf(victim->text, sizeof(victim->text), "%s", text);
    victim->quad = *q;
    victim->clip[0] = c->cx1; victim->clip[1] = c->cy1; victim->clip[2] = c->cx2; victim->clip[3] = c->cy2;
    victim->mask = m;
    victim->used = ++text_clock;
    return &victim->mask;
}

/* PerspectiveText::panel, with an optional screen-x window for word wipes.
 * Upstream: dimmed by darkening, drawn opaque - a dimmed figure is grey over
 * the picture, not seen through. */
static void panel_text_span(const ctx_t *c, const char *text, bool left, float x, float y,
                            float size, bool right_align, rgbf_t rgb, float alpha,
                            int x_from, int x_to) {
    if (!text || !*text || alpha <= 0 || c->no_text) return;
    size *= c->scale;
    const float advance = airy_canopy_font_advance(text);
    if (advance <= 0) return;
    /* The bitmap width the GLES text texture has (FontAtlas::rasterize). */
    const int bw = ((int)ceilf(advance + 6) + 15) & ~15;
    const airy_canopy_quad_t q = airy_canopy_text_quad(c->w, c->h, left, x, y, size, (float)bw,
                                                       advance, right_align, c->scale, true);
    const airy_canopy_a8_t *m = warped_text(c, text, &q, bw, NULL);
    if (!m) return;
    const float k = alpha < 1 ? alpha : 1;
    airy_canopy_blend_span(c->s, m, pack(darken(rgb, k)), 1.0f, x_from, x_to);
}
static void panel_text(const ctx_t *c, const char *text, bool left, float x, float y, float size,
                       bool right_align, rgbf_t rgb, float alpha) {
    panel_text_span(c, text, left, x, y, size, right_align, rgb, alpha, -1000000, 1000000);
}

/* AIRYFIRM stability: the wing's quads (rails, track segments, rules) keep
 * their geometry from one repaint to the next - only colour and opacity
 * change - so each coverage mask is kept, keyed by its exact corners and
 * clip. The same key gives the same bytes: the picture is unchanged, and a
 * repaint no longer re-rasterizes ~100 quads a wing. Bounded in entries and
 * bytes; past the bound a mask is made and dropped as before. */
#define QUAD_CACHE 512
#define QUAD_CACHE_PROBE 8
#define QUAD_CACHE_MAX_BYTES (2u * 1024u * 1024u)
_Static_assert(sizeof(airy_canopy_quad_t) == 8 * sizeof(float), "quad key has no padding");
typedef struct {
    airy_canopy_quad_t q;
    int clip[4];
    bool used, ok;
    uint32_t age;
    airy_canopy_a8_t mask;
} quad_entry_t;
static quad_entry_t quad_cache[QUAD_CACHE];
static size_t quad_cache_bytes;
static uint32_t quad_tick, quad_misses;

static uint32_t quad_hash(const airy_canopy_quad_t *q, const int clip[4]) {
    uint32_t h = 2166136261u;
    const uint8_t *b = (const uint8_t *)q;
    for (size_t i = 0; i < sizeof(*q); i++) h = (h ^ b[i]) * 16777619u;
    b = (const uint8_t *)clip;
    for (size_t i = 0; i < 4 * sizeof(int); i++) h = (h ^ b[i]) * 16777619u;
    return h;
}

static void quad_drop(quad_entry_t *e) {
    if (e->used && e->mask.pixels) quad_cache_bytes -= (size_t)e->mask.width * e->mask.height;
    airy_canopy_a8_free(&e->mask);
    e->used = e->ok = false;
}

static void fill_quad(const ctx_t *c, airy_canopy_quad_t q, rgbf_t rgb, float opa) {
    const int clip[4] = {c->cx1, c->cy1, c->cx2, c->cy2};
    const uint32_t h = quad_hash(&q, clip);
    quad_entry_t *slot = NULL;
    for (int k = 0; k < QUAD_CACHE_PROBE; k++) {
        quad_entry_t *e = &quad_cache[(h + (uint32_t)k) % QUAD_CACHE];
        if (e->used && !memcmp(&e->q, &q, sizeof(q)) && !memcmp(e->clip, clip, sizeof(clip))) {
            e->age = ++quad_tick;
            if (e->ok) airy_canopy_blend(c->s, &e->mask, pack(rgb), opa);
            return;
        }
        if (!slot || !e->used || (slot->used && e->age < slot->age)) slot = e;   /* empty first, else the oldest */
    }
    quad_misses++;
    airy_canopy_a8_t m = {0};
    const bool ok = airy_canopy_quad_mask(&q, clip[0], clip[1], clip[2], clip[3], &m);
    if (ok) airy_canopy_blend(c->s, &m, pack(rgb), opa);
    const size_t bytes = ok && m.pixels ? (size_t)m.width * m.height : 0;
    quad_drop(slot);
    if (quad_cache_bytes + bytes > QUAD_CACHE_MAX_BYTES) { airy_canopy_a8_free(&m); return; }
    slot->q = q;
    memcpy(slot->clip, clip, sizeof(clip));
    slot->used = true;
    slot->ok = ok;
    slot->age = ++quad_tick;
    slot->mask = m;          /* owned by the cache now */
    if (!ok) airy_canopy_a8_free(&slot->mask);
    quad_cache_bytes += bytes;
}

static airy_canopy_point_t P(const ctx_t *c, float x, float y) {
    return airy_canopy_project(c->w, c->h, c->left, x, y, c->scale);
}

/* HudView::track: segments that narrow by a third towards the centre. */
static void track(const ctx_t *c, float start, float end, float y, float height, int segments,
                  float level, rgbf_t rgb, float alpha, float block, float lit_k) {
    if (segments < 1) return;
    const float pitch = (end - start) / (segments * (1 - 0.32f / 2));
    float cursor = start;
    int shown = (int)(level * segments + 0.5f), revealed = (int)(block * segments + 0.5f);
    shown = shown < 0 ? 0 : shown > segments ? segments : shown;
    revealed = revealed < 0 ? 0 : revealed > segments ? segments : revealed;
    for (int i = 0; i < segments && i < revealed; ++i) {
        const float factor = 1 - 0.32f * i / (segments - 1 > 1 ? segments - 1 : 1);
        const float step = pitch * factor, width = step * 10 / 13;
        airy_canopy_quad_t q;
        q.p[0] = P(c, cursor, y - height * factor);
        q.p[1] = P(c, cursor + width, y - height * factor);
        q.p[2] = P(c, cursor + width, y);
        q.p[3] = P(c, cursor, y);
        const float opa = (i < shown ? (0.7f + 0.3f * (1 - (float)i / segments)) * lit_k : 0.12f) * alpha;
        fill_quad(c, q, rgb, opa);
        cursor += step;
    }
}

/* One piece of a rail: 2.2 rows thick through the perspective, with the
 * GLES feather (1.2 px at 1080p each side) read as one feather's width more. */
static void rail_piece(const ctx_t *c, float x0, float x1, float y, rgbf_t rgb, float opa) {
    const float xm = (x0 + x1) / 2;
    const airy_canopy_point_t t0 = P(c, xm, y - 1.1f), t1 = P(c, xm, y + 1.1f);
    const float px = hypotf(t1.x - t0.x, t1.y - t0.y) / 2.2f;   /* pixels per row here */
    const float half = 1.1f + (px > 0 ? (c->h / 1080.0f * 1.2f) / px / 2 : 0);
    airy_canopy_quad_t q;
    q.p[0] = P(c, x0, y - half);
    q.p[1] = P(c, x1, y - half);
    q.p[2] = P(c, x1, y + half);
    q.p[3] = P(c, x0, y + half);
    fill_quad(c, q, rgb, opa);
}

static void ellipse(const ctx_t *c, airy_canopy_point_t a, airy_canopy_point_t b, rgbf_t rgb, float opa) {
    const float x1 = fminf(a.x, b.x), x2 = fmaxf(a.x, b.x), y1 = fminf(a.y, b.y), y2 = fmaxf(a.y, b.y);
    const float cx = (x1 + x2) / 2, cy = (y1 + y2) / 2, rx = (x2 - x1) / 2, ry = (y2 - y1) / 2;
    if (rx <= 0 || ry <= 0) return;
    airy_canopy_a8_t m = {0};
    m.x = (int)floorf(x1); m.y = (int)floorf(y1);
    m.width = (int)ceilf(x2) - m.x; m.height = (int)ceilf(y2) - m.y;
    if (m.width <= 0 || m.height <= 0 || m.width > 256 || m.height > 256) return;
    m.pixels = calloc((size_t)m.width * m.height, 1);
    if (!m.pixels) return;
    for (int y = 0; y < m.height; y++)
        for (int x = 0; x < m.width; x++) {
            int hits = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++) {
                    const float dx = (m.x + x + (sx + 0.5f) / 4 - cx) / rx;
                    const float dy = (m.y + y + (sy + 0.5f) / 4 - cy) / ry;
                    hits += dx * dx + dy * dy <= 1;
                }
            m.pixels[(size_t)y * m.width + x] = (uint8_t)(hits * 255 / 16);
        }
    airy_canopy_blend(c->s, &m, pack(rgb), opa);
    airy_canopy_a8_free(&m);
}

/* The wings' grounds, baked once per screen and scale (upstream: the build
 * bakes the 1.0x mask; others once, never per frame). */
static struct { int w, h; float s; bool valid; airy_canopy_a8_t mask; } wedges[2];

static const airy_canopy_a8_t *wedge(int w, int h, bool left, float s) {
    const int i = left ? 0 : 1;
    if (!wedges[i].valid || wedges[i].w != w || wedges[i].h != h || wedges[i].s != s) {
        airy_canopy_a8_free(&wedges[i].mask);
        wedges[i].valid = airy_canopy_bake_wedge(w, h, left, s, 0, 0, w, h, &wedges[i].mask);
        wedges[i].w = w; wedges[i].h = h; wedges[i].s = s;
    }
    return wedges[i].valid ? &wedges[i].mask : NULL;
}

uint32_t airy_canopy_hud_quad_rasterizations(void) { return quad_misses; }

void airy_canopy_hud_release(void) {
    for (int i = 0; i < QUAD_CACHE; i++) quad_drop(&quad_cache[i]);
    quad_cache_bytes = 0;
    for (int i = 0; i < 2; i++) { airy_canopy_a8_free(&wedges[i].mask); wedges[i].valid = false; }
    for (int i = 0; i < TEXT_CACHE; i++) { airy_canopy_a8_free(&text_cache[i].mask); text_cache[i].used = 0; }
}

uint32_t airy_canopy_hud_text_rasterizations(void) { return text_rasterizations; }

static rgbf_t theme_alert(const airy_canopy_theme_t *th, int alert, rgbf_t normal) {
    return alert == 2 ? rgb_of(th->crit) : alert == 1 ? rgb_of(th->warn) : normal;
}
static rgbf_t link_alert(int alert, rgbf_t normal) {
    return alert >= 2 ? rgb3(kAlertRed) : alert == 1 ? rgb3(kAlertAmber) : normal;
}

static const char *row_glyph(int icon) {
    switch (icon) {
    case AIRY_CANOPY_ICON_DRONE: return "\xee\x80\x80";
    case AIRY_CANOPY_ICON_GOGGLES: return "\xee\x80\x81";
    case AIRY_CANOPY_ICON_DISTANCE: return "\xee\x80\x82";
    default: return "";
    }
}

void airy_canopy_draw_panel(airy_canopy_surface_t *s, int width, int height, float scale,
                            bool left, const airy_canopy_panel_t *p,
                            const airy_canopy_theme_t *th) {
    airy_canopy_draw_layers(s, width, height, scale, left, p, th, AIRY_CANOPY_LAYER_ALL);
}

void airy_canopy_draw_layers(airy_canopy_surface_t *s, int width, int height, float scale,
                             bool left, const airy_canopy_panel_t *p,
                             const airy_canopy_theme_t *th, int layers) {
    const bool on_text = (layers & AIRY_CANOPY_LAYER_TEXT) != 0, on_ground = (layers & AIRY_CANOPY_LAYER_GROUND) != 0;
    if (!s || !s->pixels || !p || !th || !p->visible || width <= 0 || height <= 0 || scale <= 0) return;
    ctx_t cx = {s, width, height, scale, left, airy_canopy_screen_frame(width, height, scale),
                s->x, s->y, s->x + s->width, s->y + s->height, !on_text};
    const ctx_t *c = &cx;
    const airy_canopy_frame_t *frame = &cx.frame;
    const rgbf_t text = rgb_of(th->text), accent = rgb_of(th->accent), data = rgb_of(th->data);

    /* The ground. */
    const airy_canopy_a8_t *g = wedge(width, height, left, scale);
    /* Not dimmed with the panel (p->dim, no signal): on a display without alpha
     * half a ground is a grey one, and the dimmed text on it was unreadable. */
    if (g && on_ground) airy_canopy_surface_ground(s, g, th->ground, p->shade);

    /* Sizes are in world units at 1.0x; the frame's rows are at scale. */
#define BASELINE(size) (512 - (AIRY_CANOPY_TEXT_BIG - (size)) * scale * 0.25f / frame->U)
    float state_x = left ? 60 : 150;
    const rgbf_t bullet_grey = {0.42f, 0.42f, 0.42f}, no_value = {0.45f, 0.45f, 0.45f};

    /* Headline: the big figure at the screen edge, then the smaller ones
     * inboard, a bullet before each; on the left the state word lines up on
     * the first smaller one. Right blade mirrored: units outboard of values. */
    {
        const float gap = 10 * frame->U / frame->UX;
        float x = 14;
        bool any = false, first_small = true;
        for (int i = 0; i < AIRY_CANOPY_FIGURES; ++i) {
            const airy_canopy_figure_t *fig = &p->figures[i];
            const bool big = i == 0;
            if (!fig->shown || (!big && !fig->known)) continue;
            const float a = p->dim * p->block * (fig->stale ? 0.75f : 1.0f);
            if (any) {
                panel_text(c, "\xe2\x80\xa2", left, x, BASELINE(AIRY_CANOPY_TEXT_UNIT), AIRY_CANOPY_TEXT_UNIT,
                           !left, bullet_grey, a);
                x += design_advance(c, "\xe2\x80\xa2", AIRY_CANOPY_TEXT_UNIT) + gap;
            }
            any = true;
            if (!big && first_small) { if (left) state_x = x; first_small = false; }
            if (!fig->known) {
                panel_text(c, fig->value[0] ? fig->value : "--", left, x, 512, AIRY_CANOPY_TEXT_BIG, !left,
                           no_value, 1.0f);
                x += design_advance(c, fig->value[0] ? fig->value : "--", AIRY_CANOPY_TEXT_BIG) + gap;
                continue;
            }
            const float vsize = big ? AIRY_CANOPY_TEXT_BIG : AIRY_CANOPY_TEXT_UNIT;
            const float usize = big && strlen(fig->unit) <= 2 ? AIRY_CANOPY_TEXT_UNIT : AIRY_CANOPY_TEXT_SMALL;
            const rgbf_t rgb = fig->alert ? darken(theme_alert(th, fig->alert, text), fig->blink ? 0.22f : 1.0f)
                                          : text;
            const float va = fig->alert ? a : a * (big ? 1.0f : 0.92f), ua = fig->alert ? a : a * 0.86f;
            /* Stepping by the all-zeroes width holds everything after a
             * reading still while its digits change (upstream). */
            char zeros[sizeof(fig->value)];
            strncpy(zeros, fig->value, sizeof(zeros) - 1);
            zeros[sizeof(zeros) - 1] = 0;
            for (char *q = zeros; *q; q++) if (*q >= '0' && *q <= '9') *q = '0';
            if (left) {
                panel_text(c, fig->value, true, x, BASELINE(vsize), vsize, false, rgb, va);
                x += design_advance(c, zeros, vsize);
                panel_text(c, fig->unit, true, x, BASELINE(usize), usize, false, rgb, ua);
                x += design_advance(c, fig->unit, usize);
            } else {
                panel_text(c, fig->unit, false, x, BASELINE(usize), usize, true, rgb, ua);
                x += design_advance(c, fig->unit, usize);
                panel_text(c, fig->value, false, x, BASELINE(vsize), vsize, true, rgb, va);
                x += design_advance(c, zeros, vsize);
            }
            x += gap;
        }
    }

    /* The right blade's words: inboard end where DISARMED's sits on the left. */
    if (!left && (!strcmp(p->state, "STANDBY") || !strcmp(p->state, "NO LOCK")))
        state_x = 60 + design_advance(c, "DISARMED", AIRY_CANOPY_TEXT_STATE) -
                  design_advance(c, p->state, AIRY_CANOPY_TEXT_STATE);
    const float state_width = design_advance(c, p->state, AIRY_CANOPY_TEXT_STATE);

    /* REC, on the ARM line, in a gap of its own before the state. */
    const bool rec_on = left && (p->recording || p->rec_failed[0]);
    const char *rec_word = p->recording ? "REC" : p->rec_failed;
    const float rec_dot = 8.4f, rec_sp = 6;
    const float rec_word_w = rec_on ? design_advance(c, rec_word, AIRY_CANOPY_TEXT_ROW) : 0.0f;
    const float rec_w = rec_dot + rec_sp + rec_word_w;
    const float icons_w = 0;   /* no WiFi AP / Debug icons on the BoxPro */
    const bool bar_on = rec_on;
    const float bar_w = rec_on ? icons_w + rec_w : 0.0f;
    if (p->state[0] && bar_on) state_x += bar_w + 24;
    /* The wing's surface ends at 320 (airy_canopy_wing_region): a word that
     * would be cut there ("DISARM", "FAILSA" beside REC) begins further out. */
    if (left && p->state[0] && state_x + state_width > 312)
        state_x = fmaxf(312 - state_width, bar_on ? bar_w + 40 : 14);
    const float rec_b = !p->state[0] ? state_x - 8 + bar_w + 18 : state_x - 8 - 6;
    float rec_a = rec_b - bar_w - 18;
    if (rec_a < 0) rec_a = 0;
    const float bar_x = rec_a + 8, rec_x = bar_x + icons_w;

    /* The rails, broken around REC and the state word. */
    if (on_ground) {
        float gaps[2][2];
        int ngaps = 0;
        if (bar_on) { gaps[ngaps][0] = rec_a; gaps[ngaps][1] = rec_b; ngaps++; }
        if (p->state[0]) { gaps[ngaps][0] = state_x - 8; gaps[ngaps][1] = state_x + state_width + 10; ngaps++; }
        const float ys[2] = {456.0f, 596.0f};
        for (int yi = 0; yi < 2; yi++) {
            const float y = ys[yi];
            const float reach = 252 * p->rule;
            for (int i = 0; i < 32; ++i) {
                const float x0 = -AIRY_CANOPY_BLEED + (252 + AIRY_CANOPY_BLEED) * i / 32;
                float x1 = -AIRY_CANOPY_BLEED + (252 + AIRY_CANOPY_BLEED) * (i + 1) / 32;
                if (x1 > reach) x1 = reach;
                if (x1 <= x0) continue;
                float spans[4][2];
                int nspans = 0;
                if (yi == 0 && ngaps) {
                    float from = x0;
                    for (int k = 0; k < ngaps; k++) {
                        spans[nspans][0] = from;
                        spans[nspans][1] = fminf(x1, gaps[k][0]);
                        nspans++;
                        from = fmaxf(from, gaps[k][1]);
                    }
                    spans[nspans][0] = fmaxf(x0, from);
                    spans[nspans][1] = x1;
                    nspans++;
                } else {
                    spans[0][0] = x0; spans[0][1] = x1; nspans = 1;
                }
                for (int k = 0; k < nspans; k++) {
                    const float a0 = spans[k][0], a1 = spans[k][1];
                    if (a1 <= a0) continue;
                    const float cut = clampf(p->arm_front, a0, a1);
                    for (int part = 0; part < 2; part++) {
                        const float s0 = part ? cut : a0, s1 = part ? a1 : cut;
                        if (s1 <= s0) continue;
                        const float taper = clampf((s0 - 126) / 126, 0.0f, 1.0f);
                        rail_piece(c, s0, s1, y, part ? rgb3(kRestRgb) : accent,
                                   (1 - taper * taper) * 0.8f * p->rail_dim);
                    }
                }
            }
        }
    }

    /* The two tracks, their names before them. */
    if (on_text) {
        float label_width = 0;
        for (int i = 0; i < AIRY_CANOPY_TRACKS; i++)
            if (p->tracks[i].shown) label_width = fmaxf(label_width, design_advance(c, p->tracks[i].label, AIRY_CANOPY_TEXT_LABEL));
        const float start = 14 + label_width + 12;
        for (int i = 0; i < AIRY_CANOPY_TRACKS; ++i) {
            const airy_canopy_track_t *t = &p->tracks[i];
            if (!t->shown) continue;
            const bool is_data = !t->accent;
            const float k = t->alert && t->blink ? 0.22f : 1.0f;
            const rgbf_t trgb = t->alert ? theme_alert(th, t->alert, data)
                                         : link_alert(t->link_alert, is_data ? data : accent);
            const rgbf_t lrgb = darken(t->alert ? theme_alert(th, t->alert, text)
                                                : link_alert(t->link_alert, is_data ? text : accent), k);
            const float a = p->dim * p->block * (t->stale ? 0.75f : 1.0f);
            panel_text(c, t->label, left, 14, i == 0 ? 527 : 537, AIRY_CANOPY_TEXT_LABEL, !left, lrgb, a);
            track(c, start, 271, i == 0 ? 525 : 534, i == 0 ? 9 : 4, t->segments ? t->segments : 20,
                  t->level, trgb, a, p->block, k);
        }
    }

    /* The state word, centred on the rail. */
    if (p->state[0] && on_text) {
        const float state_y = 456 + AIRY_CANOPY_TEXT_STATE * scale / frame->U / 2;
        const rgbf_t rgb = p->state_alert ? theme_alert(th, p->state_alert, accent)
                         : (left && p->armed ? accent : rgb3(kRestRgb));
        panel_text(c, p->state, left, state_x, state_y, AIRY_CANOPY_TEXT_STATE, !left, rgb, p->state_opacity);
    }

    /* REC: a round red dot (lit half of each second), then the word. */
    if (rec_on && on_text) {
        const airy_canopy_point_t a = P(c, rec_x, 456 - rec_dot / 2), b = P(c, rec_x + rec_dot, 456 + rec_dot / 2);
        if (!p->recording || p->rec_dot) ellipse(c, a, b, rgb3(kAlertRed), p->dim * p->block);
        const float wx = rec_x + rec_dot + rec_sp, ty = 456 + AIRY_CANOPY_TEXT_ROW * scale / frame->U / 2;
        if (!p->recording) {
            panel_text(c, rec_word, true, wx, ty, AIRY_CANOPY_TEXT_ROW, false, rgb3(kAlertAmber), p->dim * p->block);
        } else {
            const float ww = design_advance(c, rec_word, AIRY_CANOPY_TEXT_ROW);
            float f = ww > 0 ? (p->arm_front - wx) / ww : (p->arm_front > wx ? 1.0f : 0.0f);
            f = clampf(f, 0, 1);
            const int cut = (int)lroundf(P(c, wx + ww * f, 456).x);
            if (f >= 1) panel_text(c, rec_word, true, wx, ty, AIRY_CANOPY_TEXT_ROW, false, accent, p->dim * p->block);
            else if (f <= 0) panel_text(c, rec_word, true, wx, ty, AIRY_CANOPY_TEXT_ROW, false, text, p->dim * p->block);
            else {
                panel_text_span(c, rec_word, true, wx, ty, AIRY_CANOPY_TEXT_ROW, false, accent, p->dim * p->block, -1000000, cut);
                panel_text_span(c, rec_word, true, wx, ty, AIRY_CANOPY_TEXT_ROW, false, text, p->dim * p->block, cut, 1000000);
            }
        }
    }

    /* The two rows: whose reading it is (an icon in a slot of its own, at the
     * screen edge), then its pieces - on the right blade ending against it. */
    if (on_text) {
        const float row_alpha = p->dim * p->block;
        const float igap = 8, icon_slot = 14 * 1.35f * frame->U / frame->UX;
        for (int i = 0; i < AIRY_CANOPY_ROWS; ++i) {
            const airy_canopy_row_t *r = &p->rows[i];
            if (!r->shown) continue;
            const float y = i == 0 ? 560 : 584;
            float x = 14;
            if (r->icon != AIRY_CANOPY_ICON_NONE) {
                panel_text(c, row_glyph(r->icon), left, x, y, AIRY_CANOPY_TEXT_ROW, !left, text, row_alpha);
                x += icon_slot + igap;
            }
            const int n = r->nparts < AIRY_CANOPY_PARTS ? r->nparts : AIRY_CANOPY_PARTS;
            for (int k = 0; k < n; k++) {
                const int idx = left ? k : n - 1 - k;
                const airy_canopy_part_t *part = &r->parts[idx];
                const float gap = idx == 0 ? 0.0f : igap * part->gap / 10.0f;
                const bool icon = part->kind == AIRY_CANOPY_PART_ICON;
                const char *str = icon ? row_glyph(part->icon) : part->text;
                const rgbf_t rgb = part->kind == AIRY_CANOPY_PART_BULLET ? darken(text, 0.68f)
                                 : icon ? text : link_alert(part->alert, text);
                const float w = icon ? icon_slot : design_advance(c, str, AIRY_CANOPY_TEXT_ROW);
                if (left) {
                    x += gap;
                    panel_text(c, str, true, x, y, AIRY_CANOPY_TEXT_ROW, false, rgb, row_alpha);
                    x += w;
                } else {
                    panel_text(c, str, false, x, y, AIRY_CANOPY_TEXT_ROW, true, rgb, row_alpha);
                    x += w + gap;
                }
            }
        }
    }
    if (on_ground) airy_canopy_surface_finish(s);
#undef BASELINE
}

float airy_canopy_flat_text_width(const char *text, float pixels) {
    return text ? airy_canopy_font_advance(text) * pixels / AIRY_CANOPY_FONT_PIXELS : 0;
}

/* Flat (unprojected) text at `pixels` type size with its baseline at
 * `baseline`, the atlas scaled as PerspectiveText::canvas scales it. */
void airy_canopy_draw_flat_text(airy_canopy_surface_t *s, const char *text, float x, float baseline,
                                float pixels, uint32_t rgb, float opa) {
    if (!s || !s->pixels || !text || !*text || pixels <= 0 || opa <= 0) return;
    int w = 0, h = 0;
    uint8_t *flat = airy_canopy_font_rasterize(text, &w, &h);
    if (!flat) return;
    const float k = pixels / AIRY_CANOPY_FONT_PIXELS;
    const float top = baseline - AIRY_CANOPY_BASELINE * k;
    airy_canopy_quad_t q = {{{x, top}, {x + w * k, top}, {x + w * k, top + h * k}, {x, top + h * k}}};
    airy_canopy_a8_t m;
    if (airy_canopy_warp_alpha(flat, w, h, &q, s->x, s->y, s->x + s->width, s->y + s->height, &m))
        airy_canopy_blend(s, &m, rgb, opa);
    airy_canopy_a8_free(&m);
    free(flat);
}
