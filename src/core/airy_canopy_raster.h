/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy HUD - software raster primitives.
 * C ports of ui/projective.hpp (Homography, warp_alpha), the quad coverage
 * mask and track segments of ui_lvgl/hud_view.cpp, and bake_wedge from
 * ui_lvgl/canopy_wedge.hpp, gehee/kestrel-gnd (branch next, commit 8df3167),
 * GPL-3.0.
 *
 * Everything draws into a straight-alpha ARGB8888 surface (0xAARRGGBB in a
 * uint32_t, the layout of lv_color_t at LV_COLOR_DEPTH 32) that covers a part
 * of the screen: (x, y) is the surface's screen position.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "airy_canopy_projection.h"

typedef struct {
    int x, y, width, height;   /* screen position and size */
    uint32_t *pixels;          /* width * height, row-major */
} airy_canopy_surface_t;

/* An 8-bit coverage mask placed on the screen. pixels is owned by the caller
 * that filled it (airy_canopy_a8_free). */
typedef struct {
    int x, y, width, height;
    uint8_t *pixels;
} airy_canopy_a8_t;

void airy_canopy_a8_free(airy_canopy_a8_t *m);
void airy_canopy_surface_clear(airy_canopy_surface_t *s);

/* Exact planar perspective of the unit square onto quad q (TL TR BR BL).
 * Returns false for a degenerate or folded quad. */
bool airy_canopy_homography(const airy_canopy_quad_t *q, double inverse[9]);

/* ui/projective.hpp warp_alpha: the source A8 bitmap (src_w x src_h) drawn
 * onto quad q by inverse mapping and bilinear sampling; the result is cropped
 * to the clip rectangle (screen coordinates, x2/y2 exclusive). */
bool airy_canopy_warp_alpha(const uint8_t *src, int src_w, int src_h,
                            const airy_canopy_quad_t *q,
                            int clip_x1, int clip_y1, int clip_x2, int clip_y2,
                            airy_canopy_a8_t *out);

/* Coverage of a convex quad, 4x4 samples a pixel (hud_view.cpp quad_mask). */
bool airy_canopy_quad_mask(const airy_canopy_quad_t *q,
                           int clip_x1, int clip_y1, int clip_x2, int clip_y2,
                           airy_canopy_a8_t *out);

/* The ground under a wing (canopy_wedge.hpp bake_wedge) at UI scale s. */
bool airy_canopy_bake_wedge(int width, int height, bool left, float s,
                            int clip_x1, int clip_y1, int clip_x2, int clip_y2,
                            airy_canopy_a8_t *out);

/* The goggle has no alpha plane. The OSD goes to the FPGA as plain video, and
 * the FPGA shows the camera only where a pixel is the key grey 0x7F7F7F. So a
 * "translucent" ground is really an opaque grey one, and any mix that lands on
 * the key is a hole in the wing. These two draw for that display:
 * ground: the wing's ground in rgb, opaque, only its outline mixed with the key;
 * finish: every pixel either untouched (0) or opaque and clear of the key. */
#define AIRY_CANOPY_KEY 0x7Fu
#define AIRY_CANOPY_KEY_CLEAR 10   /* kept this far from the key; its tolerance is not documented */
void airy_canopy_surface_ground(airy_canopy_surface_t *s, const airy_canopy_a8_t *m, uint32_t rgb, float opa);
void airy_canopy_surface_finish(airy_canopy_surface_t *s);

/* Composite a mask in colour rgb (0xRRGGBB) at opacity opa (0..1). */
void airy_canopy_blend(airy_canopy_surface_t *s, const airy_canopy_a8_t *m,
                       uint32_t rgb, float opa);
/* Composite a mask, only where screen x is in [x_from, x_to). */
void airy_canopy_blend_span(airy_canopy_surface_t *s, const airy_canopy_a8_t *m,
                            uint32_t rgb, float opa, int x_from, int x_to);
/* floor(n / d), d in 1..255, n < 2^17, without a divide instruction (0 for d == 0). */
unsigned airy_canopy_div_small(unsigned n, unsigned d);
