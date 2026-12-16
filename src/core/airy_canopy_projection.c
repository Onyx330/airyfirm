/* SPDX-License-Identifier: GPL-3.0-only
 *
 * C port of the projection in ui/canopy.hpp, gehee/kestrel-gnd (branch next,
 * commit 8df3167), GPL-3.0. Every formula below keeps the original's order of
 * operations; test/airyfirm_ui/test_canopy_projection.c checks it against the
 * C++ original point by point.
 */
#include "airy_canopy_projection.h"
#include <math.h>

#define DEPTH 3.2f
#define TILT  0.26f
#define OVERSCAN 0.02f

airy_canopy_frame_t airy_canopy_frame(float frustum_w, float frustum_h,
                                      float overscan, float s, float depth) {
    airy_canopy_frame_t F;
    const float ct = cosf(TILT), st = sinf(TILT);
    const float D = depth;
    const float target_x = frustum_w - overscan;
    const float ex = target_x * D / (ct * D + target_x * st);
    const float mag = D / (D - st * ex);
    F.sd = s;
    const float base = (frustum_h * 2.0f) / 620.0f;
    F.UX = ((frustum_w * 2.0f) / 1200.0f) * F.sd / mag;
    F.U = (base * F.sd) / mag;
    F.LX = -ex;
    F.RX = ex;
    F.BY = (-frustum_h + overscan) / mag;
    return F;
}

static void frustum(int width, int height, float *fw, float *fh) {
    *fh = tanf(0.785f / 2) * DEPTH;
    *fw = *fh * (float)width / (float)height;
}

airy_canopy_frame_t airy_canopy_screen_frame(int width, int height, float s) {
    float fw, fh;
    frustum(width, height, &fw, &fh);
    return airy_canopy_frame(fw, fh, OVERSCAN, s, DEPTH);
}

float airy_canopy_frame_my(const airy_canopy_frame_t *f, float y) {
    return f->BY + (620.0f - AIRY_CANOPY_DROP - y) * f->U;
}
float airy_canopy_frame_lxo(const airy_canopy_frame_t *f, float x) { return f->LX + x * f->UX; }
float airy_canopy_frame_rxo(const airy_canopy_frame_t *f, float x) { return f->RX - x * f->UX; }

airy_canopy_point_t airy_canopy_project_world(int width, int height, bool left,
                                              float x, float y, float s, bool slant) {
    float fw, fh;
    frustum(width, height, &fw, &fh);
    const airy_canopy_frame_t f = airy_canopy_frame(fw, fh, OVERSCAN, s, DEPTH);
    const float px = left ? airy_canopy_frame_lxo(&f, 56) : airy_canopy_frame_rxo(&f, 56);
    const float py = airy_canopy_frame_my(&f, 502);
    const float angle = !slant ? 0.0f : left ? AIRY_CANOPY_SLANT_RAD : -AIRY_CANOPY_SLANT_RAD;
    const float dx = x - px, dy = y - py;
    const float sx = px + dx * cosf(angle) - dy * sinf(angle);
    const float sy = py + dx * sinf(angle) + dy * cosf(angle);
    const float yaw = left ? TILT : -TILT;
    const float mag = DEPTH / (DEPTH + sx * sinf(yaw));
    airy_canopy_point_t p = {
        width * (0.5f + sx * cosf(yaw) * mag / (2 * fw)),
        height * (0.5f - sy * mag / (2 * fh))};
    return p;
}

airy_canopy_point_t airy_canopy_project(int width, int height, bool left,
                                        float x, float y, float s) {
    const airy_canopy_frame_t f = airy_canopy_screen_frame(width, height, s);
    return airy_canopy_project_world(width, height, left,
        left ? airy_canopy_frame_lxo(&f, x) : airy_canopy_frame_rxo(&f, x),
        airy_canopy_frame_my(&f, y), s, true);
}

float airy_canopy_project_gain(int width, int height, bool left,
                               float x, float y, float s) {
    const airy_canopy_frame_t f = airy_canopy_screen_frame(width, height, s);
    const float wx = left ? airy_canopy_frame_lxo(&f, x) : airy_canopy_frame_rxo(&f, x);
    const float wy = airy_canopy_frame_my(&f, y);
    const float px = left ? airy_canopy_frame_lxo(&f, 56) : airy_canopy_frame_rxo(&f, 56);
    const float py = airy_canopy_frame_my(&f, 502);
    const float angle = left ? AIRY_CANOPY_SLANT_RAD : -AIRY_CANOPY_SLANT_RAD;
    const float sx = px + (wx - px) * cosf(angle) - (wy - py) * sinf(angle);
    const float yaw = left ? TILT : -TILT;
    return DEPTH / (DEPTH + sx * sinf(yaw));
}

airy_canopy_quad_t airy_canopy_text_quad(int width, int height, bool left,
                                         float x, float y, float scale,
                                         float bitmap_width, float advance,
                                         bool right_align, float s, bool slant) {
    const airy_canopy_frame_t f = airy_canopy_screen_frame(width, height, s);
    float wx = left ? airy_canopy_frame_lxo(&f, x) : airy_canopy_frame_rxo(&f, x);
    if (right_align) wx -= advance * scale / AIRY_CANOPY_CELL_HEIGHT;
    const float wy = airy_canopy_frame_my(&f, y);
    const float w = bitmap_width * scale / AIRY_CANOPY_CELL_HEIGHT;
    airy_canopy_quad_t q;
    q.p[0] = airy_canopy_project_world(width, height, left, wx, wy + scale, s, slant);
    q.p[1] = airy_canopy_project_world(width, height, left, wx + w, wy + scale, s, slant);
    q.p[2] = airy_canopy_project_world(width, height, left, wx + w, wy, s, slant);
    q.p[3] = airy_canopy_project_world(width, height, left, wx, wy, s, slant);
    return q;
}
