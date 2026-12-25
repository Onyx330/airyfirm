/* SPDX-License-Identifier: GPL-3.0-only  -  see airy_canopy_motion.h */
#include "airy_canopy_motion.h"
#include <string.h>

static float unit(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float ease_out(float t) { t = 1 - t; return 1 - t * t * t; }

/* A straight-alpha text pixel at brightness k (0..256) on an opaque ground pixel. */
static inline uint32_t mix(uint32_t under, uint32_t over, unsigned k) {
    const unsigned a = ((over >> 24) * k) >> 8, b = 255 - a;
    uint32_t o = 0xFF000000u;
    for (int sh = 0; sh <= 16; sh += 8)
        o |= ((((over >> sh) & 0xFF) * a + ((under >> sh) & 0xFF) * b + 127) * 0x8081u >> 23) << sh;
    return o;
}

void airy_canopy_motion_frame(airy_canopy_surface_t *out, const airy_canopy_surface_t *ground,
                              const airy_canopy_surface_t *text, bool left, float cx, float cy, float at) {
    if (!out || !out->pixels || !ground || !ground->pixels || !text || !text->pixels) return;
    const int w = out->width, h = out->height;
    if (ground->width != w || ground->height != h || text->width != w || text->height != h || w <= 0 || h <= 0) return;
    /* The ground: from wholly outside the picture's edge to its place. */
    int off = (int)((1 - ease_out(unit(at / AIRY_CANOPY_GROUND_MS))) * w + 0.5f);
    if (off > w) off = w;
    for (int y = 0; y < h; y++) {
        uint32_t *o = out->pixels + (size_t)y * w;
        const uint32_t *g = ground->pixels + (size_t)y * w;
        if (left) {
            memcpy(o, g + off, (size_t)(w - off) * 4);
            memset(o + (w - off), 0, (size_t)off * 4);
        } else {
            memset(o, 0, (size_t)off * 4);
            memcpy(o + off, g, (size_t)(w - off) * 4);
        }
    }
    const float u = unit((at - AIRY_CANOPY_TEXT_MS) / (AIRY_CANOPY_IN_MS - AIRY_CANOPY_TEXT_MS));
    if (u <= 0) return;
    const float scale = AIRY_CANOPY_DEPTH_FROM + (1 - AIRY_CANOPY_DEPTH_FROM) * ease_out(u);
    const unsigned k = (unsigned)(u * 256);
    /* Screen pixel p shows the wing's c + (p - c) / scale; in 1/65536. */
    const int step = (int)(65536 / scale);
    const int x0 = (int)((cx + (0.5f - cx) / scale) * 65536), y0 = (int)((cy + (0.5f - cy) / scale) * 65536);
    for (int y = 0; y < h; y++) {
        const int sy = (y0 + y * step) >> 16;
        if (sy < 0 || sy >= h) continue;
        const uint32_t *t = text->pixels + (size_t)sy * w;
        uint32_t *o = out->pixels + (size_t)y * w;
        for (int x = 0, sx = x0; x < w; x++, sx += step) {
            const int ix = sx >> 16;
            if (ix < 0 || ix >= w) continue;
            const uint32_t v = t[ix];
            if (!(v >> 24)) continue;
            if (o[x]) o[x] = mix(o[x], v, k);
            else if (k >= 128) o[x] = v;   /* the state word stands half over the picture: there never dim, that is grey dirt */
        }
    }
    airy_canopy_surface_finish(out);
}
