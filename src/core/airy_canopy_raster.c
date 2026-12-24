/* SPDX-License-Identifier: GPL-3.0-only
 *
 * C ports of ui/projective.hpp, hud_view.cpp quad_mask and
 * canopy_wedge.hpp bake_wedge, gehee/kestrel-gnd (next, 8df3167), GPL-3.0.
 */
#include "airy_canopy_raster.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* No single mask may exceed what the wings can need: bounds the allocation
 * whatever the projection is given. */
#define AIRY_CANOPY_MAX_MASK (1024 * 1024)

void airy_canopy_a8_free(airy_canopy_a8_t *m) {
    if (!m) return;
    free(m->pixels);
    m->pixels = NULL;
    m->width = m->height = 0;
}

void airy_canopy_surface_clear(airy_canopy_surface_t *s) {
    if (s && s->pixels && s->width > 0 && s->height > 0)
        memset(s->pixels, 0, (size_t)s->width * s->height * sizeof(uint32_t));
}

static bool finite_point(airy_canopy_point_t p) { return isfinite(p.x) && isfinite(p.y); }

bool airy_canopy_homography(const airy_canopy_quad_t *quad, double inverse[9]) {
    const airy_canopy_point_t *q = quad->p;
    double sign = 0;
    for (int i = 0; i < 4; ++i) {
        const airy_canopy_point_t a = q[i], b = q[(i + 1) % 4], c = q[(i + 2) % 4];
        if (!finite_point(a)) return false;
        const double cross = (double)(b.x - a.x) * (c.y - b.y) - (double)(b.y - a.y) * (c.x - b.x);
        if (!isfinite(cross) || fabs(cross) < 1e-8 || (sign != 0 && cross * sign < 0)) return false;
        sign = cross;
    }
    const double dx1 = q[1].x - q[2].x, dx2 = q[3].x - q[2].x;
    const double dy1 = q[1].y - q[2].y, dy2 = q[3].y - q[2].y;
    const double dx3 = q[0].x - q[1].x + q[2].x - q[3].x;
    const double dy3 = q[0].y - q[1].y + q[2].y - q[3].y;
    const double det = dx1 * dy2 - dx2 * dy1;
    if (fabs(det) < 1e-12) return false;
    const double g = (dx3 * dy2 - dx2 * dy3) / det;
    const double h = (dx1 * dy3 - dx3 * dy1) / det;
    const double m[9] = {q[1].x - q[0].x + g * q[1].x, q[3].x - q[0].x + h * q[3].x, q[0].x,
                         q[1].y - q[0].y + g * q[1].y, q[3].y - q[0].y + h * q[3].y, q[0].y, g, h, 1};
    inverse[0] = m[4] * m[8] - m[5] * m[7]; inverse[1] = m[2] * m[7] - m[1] * m[8]; inverse[2] = m[1] * m[5] - m[2] * m[4];
    inverse[3] = m[5] * m[6] - m[3] * m[8]; inverse[4] = m[0] * m[8] - m[2] * m[6]; inverse[5] = m[2] * m[3] - m[0] * m[5];
    inverse[6] = m[3] * m[7] - m[4] * m[6]; inverse[7] = m[1] * m[6] - m[0] * m[7]; inverse[8] = m[0] * m[4] - m[1] * m[3];
    const double determinant = m[0] * inverse[0] + m[1] * inverse[3] + m[2] * inverse[6];
    return fabs(determinant) >= 1e-12;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* The quad's bounding box, cropped to the clip rectangle. */
static bool quad_box(const airy_canopy_quad_t *q, int cx1, int cy1, int cx2, int cy2,
                     airy_canopy_a8_t *out) {
    float minx = q->p[0].x, maxx = minx, miny = q->p[0].y, maxy = miny;
    for (int i = 1; i < 4; i++) {
        if (q->p[i].x < minx) minx = q->p[i].x;
        if (q->p[i].x > maxx) maxx = q->p[i].x;
        if (q->p[i].y < miny) miny = q->p[i].y;
        if (q->p[i].y > maxy) maxy = q->p[i].y;
    }
    if (!isfinite(minx) || !isfinite(maxx) || !isfinite(miny) || !isfinite(maxy)) return false;
    const int x1 = (int)floorf(clampf(minx, (float)cx1, (float)cx2));
    const int y1 = (int)floorf(clampf(miny, (float)cy1, (float)cy2));
    const int x2 = (int)ceilf(clampf(maxx, (float)cx1, (float)cx2));
    const int y2 = (int)ceilf(clampf(maxy, (float)cy1, (float)cy2));
    out->x = x1; out->y = y1; out->width = x2 - x1; out->height = y2 - y1;
    out->pixels = NULL;
    if (out->width <= 0 || out->height <= 0) { out->width = out->height = 0; return false; }
    if ((size_t)out->width * out->height > AIRY_CANOPY_MAX_MASK) { out->width = out->height = 0; return false; }
    out->pixels = calloc((size_t)out->width * out->height, 1);
    if (!out->pixels) { out->width = out->height = 0; return false; }
    return true;
}

/* Averages n x n source pixels into one. The atlas is drawn at a third to a
 * tenth of its size; one bilinear sample a pixel then looks at 4 of up to 100
 * source pixels and whole strokes fall between the samples ("CELL" and "RC LQ"
 * lost strokes, on the goggle as in the emulator). The GPU original has its
 * minification filter for this. */
static uint8_t *shrink(const uint8_t *src, int w, int h, int n, int *ow, int *oh) {
    /* With an empty border of one, so the sampler needs no bounds checks. */
    *ow = (w + n - 1) / n; *oh = (h + n - 1) / n;
    const int stride = *ow + 2;
    uint8_t *out = calloc((size_t)stride * (*oh + 2), 1);
    if (!out) return NULL;
    if (n == 1) {
        for (int y = 0; y < h; y++) memcpy(out + (size_t)(y + 1) * stride + 1, src + (size_t)y * w, (size_t)w);
        return out;
    }
    const uint32_t scale = (65536u + (unsigned)(n * n) / 2) / (unsigned)(n * n);
    for (int y = 0; y < *oh; y++) {
        const int y1 = (y + 1) * n < h ? (y + 1) * n : h;
        uint8_t *o = out + (size_t)(y + 1) * stride + 1;
        for (int x = 0; x < *ow; x++) {
            unsigned sum = 0;
            const int x0 = x * n, x1 = x0 + n < w ? x0 + n : w;
            for (int v = y * n; v < y1; v++) { const uint8_t *r = src + (size_t)v * w; for (int u = x0; u < x1; u++) sum += r[u]; }
            sum = (sum * scale + 32768) >> 16;
            o[x] = (uint8_t)(sum > 255 ? 255 : sum);
        }
    }
    return out;
}

static float side(airy_canopy_point_t a, airy_canopy_point_t b) { return hypotf(a.x - b.x, a.y - b.y); }

bool airy_canopy_warp_alpha(const uint8_t *src, int src_w, int src_h,
                            const airy_canopy_quad_t *q,
                            int cx1, int cy1, int cx2, int cy2,
                            airy_canopy_a8_t *out) {
    memset(out, 0, sizeof(*out));
    if (!src || src_w <= 0 || src_w > 4096 || src_h <= 0 || src_h > 512) return false;
    double m[9];
    if (!airy_canopy_homography(q, m)) return false;
    if (!quad_box(q, cx1, cy1, cx2, cy2, out)) return false;
    /* How many source pixels one screen pixel spans, at the larger end. */
    const float tall = fmaxf(side(q->p[0], q->p[3]), side(q->p[1], q->p[2]));
    const float ratio = tall > 0 ? src_h / tall : 1;
    /* Two by two samples a pixel, on a source averaged to about half a screen
     * pixel: sharper than one sample on a source averaged to a whole one. */
    const bool fine = ratio > 1.4f;
    int n = (int)(ratio / 2 + 0.3f);
    if (n < 1) n = 1;
    if (n > 32) n = 32;
    const float full_w = (float)src_w / n * 256.0f, full_h = (float)src_h / n * 256.0f;   /* in 1/256 of a source pixel */
    int sw, sh;
    uint8_t *small = shrink(src, src_w, src_h, n, &sw, &sh);
    if (!small) { airy_canopy_a8_free(out); return false; }
    const int stride = sw + 2, subs = fine ? 2 : 1;
    const float du = (float)(m[0] / subs), dv = (float)(m[3] / subs), dd = (float)(m[6] / subs);
    for (int y = 0; y < out->height; ++y) {
        uint8_t *o = &out->pixels[(size_t)y * out->width];
        for (int row = 0; row < subs; row++) {
            const double px = out->x + 0.5 / subs, py = out->y + y + (row + 0.5) / subs;
            float nx = (float)(m[0] * px + m[1] * py + m[2]), ny = (float)(m[3] * px + m[4] * py + m[5]);
            float den = (float)(m[6] * px + m[7] * py + m[8]);
            for (int x = 0; x < out->width; ++x) {
                unsigned sum = 0;
                for (int k = 0; k < subs; k++, nx += du, ny += dv, den += dd) {
                    /* 0 <= nx/den <= 1 and the same for ny, before dividing */
                    const float a = den < 0 ? -nx : nx, b = den < 0 ? -ny : ny, e = den < 0 ? -den : den;
                    if (!(a >= 0 && a <= e && b >= 0 && b <= e) || e < 1e-12f) continue;
                    const float r = 1.0f / e;
                    /* + 128: half a pixel into the border, never negative */
                    const int sx = (int)(a * r * full_w) + 128, sy = (int)(b * r * full_h) + 128;
                    int ix = sx >> 8, iy = sy >> 8;
                    if (ix > sw) ix = sw;
                    if (iy > sh) iy = sh;
                    const unsigned fx = sx & 255, fy = sy & 255;
                    const uint8_t *t = small + (size_t)iy * stride + ix;
                    const unsigned top = t[0] * (256 - fx) + t[1] * fx, low = t[stride] * (256 - fx) + t[stride + 1] * fx;
                    sum += (top * (256 - fy) + low * fy) >> 8;                   /* 0 .. 255 * 256 */
                }
                if (fine) o[x] = (uint8_t)(o[x] + (sum + 256u * (unsigned)row + 256u) / 1024u);
                else o[x] = (uint8_t)((sum + 128) >> 8);
            }
        }
    }
    free(small);
    return true;
}

bool airy_canopy_quad_mask(const airy_canopy_quad_t *quad,
                           int cx1, int cy1, int cx2, int cy2, airy_canopy_a8_t *out) {
    memset(out, 0, sizeof(*out));
    const airy_canopy_point_t *q = quad->p;
    for (int i = 0; i < 4; i++) if (!finite_point(q[i])) return false;
    if (!quad_box(quad, cx1, cy1, cx2, cy2, out)) return false;
    float orient = 0;
    for (int i = 0; i < 4; ++i) {
        const airy_canopy_point_t a = q[i], b = q[(i + 1) % 4];
        orient += (b.x - a.x) * (b.y + a.y);
    }
    const float sign = orient < 0 ? 1.0f : -1.0f;
    /* Edge i: e(px, py) = sign * ((b.x-a.x)(py-a.y) - (b.y-a.y)(px-a.x)) >= 0
     * inside, linear in px and py. A pixel whose four corners pass every edge
     * is fully covered, one whose corners all fail any edge is empty; only
     * the pixels an edge crosses take the 4x4 samples (same result as testing
     * all 16 samples everywhere: the edges are straight). */
    float ex[4], ey[4], e0[4];
    for (int i = 0; i < 4; ++i) {
        const airy_canopy_point_t a = q[i], b = q[(i + 1) % 4];
        ex[i] = -sign * (b.y - a.y);
        ey[i] = sign * (b.x - a.x);
        e0[i] = -(ex[i] * a.x + ey[i] * a.y);
    }
    for (int y = 0; y < out->height; ++y)
        for (int x = 0; x < out->width; ++x) {
            const float x0 = (float)(out->x + x), y0 = (float)(out->y + y);
            bool full = true, empty = false;
            for (int i = 0; i < 4 && !empty; ++i) {
                const float c00 = ex[i] * x0 + ey[i] * y0 + e0[i];
                const float lo = c00 + fminf(ex[i], 0) + fminf(ey[i], 0);
                const float hi = c00 + fmaxf(ex[i], 0) + fmaxf(ey[i], 0);
                if (hi < 0) empty = true;
                else if (lo < 0) full = false;
            }
            if (empty) continue;
            if (full) { out->pixels[(size_t)y * out->width + x] = 255; continue; }
            int hits = 0;
            for (int sy = 0; sy < 4; ++sy)
                for (int sx = 0; sx < 4; ++sx) {
                    const float px = x0 + (sx + 0.5f) / 4, py = y0 + (sy + 0.5f) / 4;
                    bool inside = true;
                    for (int i = 0; i < 4 && inside; ++i) inside = ex[i] * px + ey[i] * py + e0[i] >= 0;
                    hits += inside;
                }
            out->pixels[(size_t)y * out->width + x] = (uint8_t)(hits * 255 / 16);
        }
    return true;
}

/* ui/canopy.hpp kWedge*: the wing's ground, its x stops and alpha. */
static const float kWedgeX[4] = {-AIRY_CANOPY_BLEED, 156.0f, 252.0f, 300.0f};
static const float kWedgeTop[4] = {462.0f, 462.0f, 462.0f, 526.0f};
static const float kWedgeBot[4] = {590.0f, 590.0f, 590.0f, 526.0f};
/* Upstream fades 0.66 .. 0 into the picture, which needs an alpha plane. On the
 * keyed display that fade is a fog of light greys the text drowns in. */
static const float kWedgeA[4] = {0.88f, 0.84f, 0.78f, 0.74f};

typedef struct { airy_canopy_point_t p; float alpha; } wedge_vertex_t;

static float wedge_sample(wedge_vertex_t a, wedge_vertex_t b, wedge_vertex_t c, float x, float y) {
    const float det = (b.p.y - c.p.y) * (a.p.x - c.p.x) + (c.p.x - b.p.x) * (a.p.y - c.p.y);
    if (fabsf(det) < 0.0001f) return 0.0f;
    const float u = ((b.p.y - c.p.y) * (x - c.p.x) + (c.p.x - b.p.x) * (y - c.p.y)) / det;
    const float v = ((c.p.y - a.p.y) * (x - c.p.x) + (a.p.x - c.p.x) * (y - c.p.y)) / det;
    const float w = 1 - u - v;
    if (u < 0 || v < 0 || w < 0) return 0.0f;
    return u * a.alpha + v * b.alpha + w * c.alpha;
}

bool airy_canopy_bake_wedge(int width, int height, bool left, float s,
                            int cx1, int cy1, int cx2, int cy2, airy_canopy_a8_t *out) {
    memset(out, 0, sizeof(*out));
    wedge_vertex_t top[4], bottom[4];
    airy_canopy_quad_t box;   /* only its bounding box is used */
    float min_x = (float)width, min_y = (float)height, max_x = 0, max_y = 0;
    for (int i = 0; i < 4; ++i) {
        top[i].p = airy_canopy_project(width, height, left, kWedgeX[i], kWedgeTop[i], s);
        top[i].alpha = kWedgeA[i];
        bottom[i].p = airy_canopy_project(width, height, left, kWedgeX[i], kWedgeBot[i], s);
        bottom[i].alpha = kWedgeA[i];
        const airy_canopy_point_t pts[2] = {top[i].p, bottom[i].p};
        for (int k = 0; k < 2; k++) {
            if (pts[k].x < min_x) min_x = pts[k].x;
            if (pts[k].x > max_x) max_x = pts[k].x;
            if (pts[k].y < min_y) min_y = pts[k].y;
            if (pts[k].y > max_y) max_y = pts[k].y;
        }
    }
    box.p[0] = (airy_canopy_point_t){min_x - 1, min_y - 1};
    box.p[1] = (airy_canopy_point_t){max_x + 1, min_y - 1};
    box.p[2] = (airy_canopy_point_t){max_x + 1, max_y + 1};
    box.p[3] = (airy_canopy_point_t){min_x - 1, max_y + 1};
    if (cx1 < 0) cx1 = 0;
    if (cy1 < 0) cy1 = 0;
    if (cx2 > width) cx2 = width;
    if (cy2 > height) cy2 = height;
    if (!quad_box(&box, cx1, cy1, cx2, cy2, out)) return false;
    static const float offs[2] = {0.25f, 0.75f};
    for (int y = 0; y < out->height; ++y)
        for (int x = 0; x < out->width; ++x) {
            float alpha = 0;
            for (int j = 0; j < 2; j++)
                for (int k = 0; k < 2; k++) {
                    const float px = out->x + x + offs[k], py = out->y + y + offs[j];
                    float a = 0;
                    for (int i = 0; i < 3; ++i) {
                        float t = wedge_sample(top[i], bottom[i], top[i + 1], px, py);
                        if (t > a) a = t;
                        t = wedge_sample(bottom[i], bottom[i + 1], top[i + 1], px, py);
                        if (t > a) a = t;
                    }
                    alpha += a / 4;
                }
            out->pixels[(size_t)y * out->width + x] = (uint8_t)clampf(alpha * 255, 0.0f, 255.0f);
        }
    return true;
}

/* floor(n / d) for d in 1..255 and n < 2^17 without a divide: n * ceil(2^32 / d)
 * >> 32 is exact there (the error n * (ceil(2^32/d) * d - 2^32) / 2^32 stays
 * below 1/d; checked for every n and d by test_canopy_projection). The BoxPro
 * toolchain targets Cortex-A9, which has no divide instruction: each '/' by a
 * variable was a __udivsi3 call, three per blended pixel (stability round 3). */
static const uint64_t kRecip[256] = {
    0x0ull, 0x100000000ull, 0x80000000ull, 0x55555556ull,
    0x40000000ull, 0x33333334ull, 0x2aaaaaabull, 0x24924925ull,
    0x20000000ull, 0x1c71c71dull, 0x1999999aull, 0x1745d175ull,
    0x15555556ull, 0x13b13b14ull, 0x12492493ull, 0x11111112ull,
    0x10000000ull, 0xf0f0f10ull, 0xe38e38full, 0xd79435full,
    0xccccccdull, 0xc30c30dull, 0xba2e8bbull, 0xb21642dull,
    0xaaaaaabull, 0xa3d70a4ull, 0x9d89d8aull, 0x97b425full,
    0x924924aull, 0x8d3dcb1ull, 0x8888889ull, 0x8421085ull,
    0x8000000ull, 0x7c1f07dull, 0x7878788ull, 0x7507508ull,
    0x71c71c8ull, 0x6eb3e46ull, 0x6bca1b0ull, 0x6906907ull,
    0x6666667ull, 0x63e7064ull, 0x6186187ull, 0x5f417d1ull,
    0x5d1745eull, 0x5b05b06ull, 0x590b217ull, 0x572620bull,
    0x5555556ull, 0x539782aull, 0x51eb852ull, 0x5050506ull,
    0x4ec4ec5ull, 0x4d4873full, 0x4bda130ull, 0x4a7904bull,
    0x4924925ull, 0x47dc120ull, 0x469ee59ull, 0x456c798ull,
    0x4444445ull, 0x4325c54ull, 0x4210843ull, 0x4104105ull,
    0x4000000ull, 0x3f03f04ull, 0x3e0f83full, 0x3d22636ull,
    0x3c3c3c4ull, 0x3b5cc0full, 0x3a83a84ull, 0x39b0ad2ull,
    0x38e38e4ull, 0x381c0e1ull, 0x3759f23ull, 0x369d037ull,
    0x35e50d8ull, 0x3531dedull, 0x3483484ull, 0x33d91d3ull,
    0x3333334ull, 0x3291620ull, 0x31f3832ull, 0x3159722ull,
    0x30c30c4ull, 0x3030304ull, 0x2fa0be9ull, 0x2f14991ull,
    0x2e8ba2full, 0x2e05c0cull, 0x2d82d83ull, 0x2d02d03ull,
    0x2c8590cull, 0x2c0b02dull, 0x2b93106ull, 0x2b1da47ull,
    0x2aaaaabull, 0x2a3a0feull, 0x29cbc15ull, 0x295fad5ull,
    0x28f5c29ull, 0x288df0dull, 0x2828283ull, 0x27c4598ull,
    0x2762763ull, 0x2702703ull, 0x26a43a0ull, 0x2647c6aull,
    0x25ed098ull, 0x2593f6aull, 0x253c826ull, 0x24e6a18ull,
    0x2492493ull, 0x243f6f1ull, 0x23ee090ull, 0x239e0d6ull,
    0x234f72dull, 0x2302303ull, 0x22b63ccull, 0x226b903ull,
    0x2222223ull, 0x21d9eaeull, 0x2192e2aull, 0x214d022ull,
    0x2108422ull, 0x20c49bbull, 0x2082083ull, 0x2040811ull,
    0x2000000ull, 0x1fc07f1ull, 0x1f81f82ull, 0x1f4465aull,
    0x1f07c20ull, 0x1ecc07cull, 0x1e9131bull, 0x1e573adull,
    0x1e1e1e2ull, 0x1de5d6full, 0x1dae608ull, 0x1d77b66ull,
    0x1d41d42ull, 0x1d0cb59ull, 0x1cd8569ull, 0x1ca4b31ull,
    0x1c71c72ull, 0x1c3f8f1ull, 0x1c0e071ull, 0x1bdd2b9ull,
    0x1bacf92ull, 0x1b7d6c4ull, 0x1b4e81cull, 0x1b20365ull,
    0x1af286cull, 0x1ac5702ull, 0x1a98ef7ull, 0x1a6d01bull,
    0x1a41a42ull, 0x1a16d40ull, 0x19ec8eaull, 0x19c2d15ull,
    0x199999aull, 0x1970e50ull, 0x1948b10ull, 0x1920fb5ull,
    0x18f9c19ull, 0x18d3019ull, 0x18acb91ull, 0x1886e60ull,
    0x1861862ull, 0x183c978ull, 0x1818182ull, 0x17f4060ull,
    0x17d05f5ull, 0x17ad221ull, 0x178a4c9ull, 0x1767dcfull,
    0x1745d18ull, 0x1724288ull, 0x1702e06ull, 0x16e1f77ull,
    0x16c16c2ull, 0x16a13ceull, 0x1681682ull, 0x1661ec7ull,
    0x1642c86ull, 0x1623fa8ull, 0x1605817ull, 0x15e75bcull,
    0x15c9883ull, 0x15ac057ull, 0x158ed24ull, 0x1571ed4ull,
    0x1555556ull, 0x1539095ull, 0x151d07full, 0x1501502ull,
    0x14e5e0bull, 0x14cab89ull, 0x14afd6bull, 0x149539full,
    0x147ae15ull, 0x1460cbdull, 0x1446f87ull, 0x142d663ull,
    0x1414142ull, 0x13fb014ull, 0x13e22ccull, 0x13c995bull,
    0x13b13b2ull, 0x13991c3ull, 0x1381382ull, 0x13698e0ull,
    0x13521d0ull, 0x133ae46ull, 0x1323e35ull, 0x130d191ull,
    0x12f684cull, 0x12e025dull, 0x12c9fb5ull, 0x12b404bull,
    0x129e413ull, 0x1288b02ull, 0x127350cull, 0x125e228ull,
    0x124924aull, 0x1234568ull, 0x121fb79ull, 0x120b471ull,
    0x11f7048ull, 0x11e2ef4ull, 0x11cf06bull, 0x11bb4a5ull,
    0x11a7b97ull, 0x1194539ull, 0x1181182ull, 0x116e069ull,
    0x115b1e6ull, 0x11485f1ull, 0x1135c82ull, 0x112358full,
    0x1111112ull, 0x10fef02ull, 0x10ecf57ull, 0x10db20bull,
    0x10c9715ull, 0x10b7e6full, 0x10a6811ull, 0x10953f4ull,
    0x1084211ull, 0x1073261ull, 0x10624deull, 0x1051980ull,
    0x1041042ull, 0x103091cull, 0x1020409ull, 0x1010102ull,
};
static inline unsigned div_small(unsigned n, unsigned d) { return (unsigned)(((uint64_t)n * kRecip[d]) >> 32); }

unsigned airy_canopy_div_small(unsigned n, unsigned d) { return d ? div_small(n, d) : 0; }

static inline void over(uint32_t *d, uint32_t rgb, unsigned a /* 0..255 */) {
    if (!a) return;
    const uint32_t dst = *d;
    const unsigned da = dst >> 24;
    /* Exact shortcuts of the general case below: an opaque source gives
     * oa = 255 and c = (sc * 255 + 127) / 255 = sc; an empty destination
     * gives oa = a and c = (sc * a + a / 2) / a = sc. */
    if (a == 255 || da == 0) { *d = (a == 255 ? 0xFF000000u : (uint32_t)a << 24) | (rgb & 0xFFFFFFu); return; }
    if (da == 255) { /* the usual case on the opaque ground: the general formula with oa = 255 */
        uint32_t o = 0xFF000000u;
        for (int sh = 0; sh <= 16; sh += 8)
            o |= ((((rgb >> sh) & 0xFF) * a + ((dst >> sh) & 0xFF) * (255 - a) + 127) * 0x8081u >> 23) << sh;
        *d = o;
        return;
    }
    const unsigned oa = a + da * (255 - a) / 255;
    if (!oa) { *d = 0; return; }
    unsigned c[3];
    for (int k = 0; k < 3; k++) {
        const unsigned sc = (rgb >> (16 - 8 * k)) & 0xFF;
        const unsigned dc = (dst >> (16 - 8 * k)) & 0xFF;
        c[k] = div_small(sc * a + dc * da * (255 - a) / 255 + oa / 2, oa);
        if (c[k] > 255) c[k] = 255;
    }
    *d = (oa << 24) | (c[0] << 16) | (c[1] << 8) | c[2];
}

/* rgb at a over the key, or nothing where that is as good as the key. */
static uint32_t on_key(uint32_t rgb, unsigned a) {
    if (a < 24) return 0;
    uint32_t o = 0xFF000000u;
    for (int sh = 0; sh <= 16; sh += 8)
        o |= ((((rgb >> sh) & 0xFF) * a + AIRY_CANOPY_KEY * (255 - a) + 127) / 255) << sh;
    return o;
}

void airy_canopy_surface_ground(airy_canopy_surface_t *s, const airy_canopy_a8_t *m, uint32_t rgb, float opa) {
    if (!s || !s->pixels || !m || !m->pixels || opa <= 0) return;
    const unsigned k = (unsigned)lroundf(clampf(opa, 0, 1) * 256);
    uint32_t lut[256];
    for (unsigned i = 0; i < 256; i++) lut[i] = on_key(rgb, (i * k) >> 8);
    int x0 = m->x > s->x ? m->x : s->x, x1 = m->x + m->width < s->x + s->width ? m->x + m->width : s->x + s->width;
    for (int y = 0; y < m->height; y++) {
        const int sy = m->y + y - s->y;
        if (sy < 0 || sy >= s->height) continue;
        const uint8_t *src = m->pixels + (size_t)y * m->width - m->x;
        uint32_t *dst = s->pixels + (size_t)sy * s->width - s->x;
        for (int x = x0; x < x1; x++) dst[x] = lut[src[x]];
    }
}

void airy_canopy_surface_finish(airy_canopy_surface_t *s) {
    if (!s || !s->pixels) return;
    const unsigned lo = AIRY_CANOPY_KEY - AIRY_CANOPY_KEY_CLEAR, span = 2 * AIRY_CANOPY_KEY_CLEAR;
    for (size_t i = 0, n = (size_t)s->width * s->height; i < n; i++) {
        uint32_t c = s->pixels[i];
        if (!c) continue;
        if (c < 0xFF000000u) s->pixels[i] = c = on_key(c, c >> 24);
        const unsigned g = (c >> 8) & 0xFF;
        if (g - lo > span || ((c >> 16) & 0xFF) - lo > span || (c & 0xFF) - lo > span || !c) continue;
        const uint32_t v = g < AIRY_CANOPY_KEY ? lo - 1 : lo + span + 1;
        s->pixels[i] = 0xFF000000u | v << 16 | v << 8 | v;
    }
}

void airy_canopy_blend_span(airy_canopy_surface_t *s, const airy_canopy_a8_t *m,
                            uint32_t rgb, float opa, int x_from, int x_to) {
    if (!s || !s->pixels || !m || !m->pixels || opa <= 0) return;
    const unsigned k = (unsigned)lroundf(clampf(opa, 0, 1) * 256);
    /* The columns where the mask, [x_from, x_to) and the surface overlap,
     * once per mask instead of per pixel (same pixels, same order). */
    int gx0 = m->x, gx1 = m->x + m->width;
    if (gx0 < x_from) gx0 = x_from;
    if (gx0 < s->x) gx0 = s->x;
    if (gx1 > x_to) gx1 = x_to;
    if (gx1 > s->x + s->width) gx1 = s->x + s->width;
    if (gx0 >= gx1) return;
    for (int y = 0; y < m->height; y++) {
        const int sy = m->y + y - s->y;
        if (sy < 0 || sy >= s->height) continue;
        const uint8_t *src = m->pixels + (size_t)y * m->width + (gx0 - m->x);
        uint32_t *dst = s->pixels + (size_t)sy * s->width + (gx0 - s->x);
        for (int i = 0, n = gx1 - gx0; i < n; i++) {
            const unsigned a = (src[i] * k) >> 8;
            if (a) over(&dst[i], rgb, a > 255 ? 255 : a);
        }
    }
}

void airy_canopy_blend(airy_canopy_surface_t *s, const airy_canopy_a8_t *m, uint32_t rgb, float opa) {
    airy_canopy_blend_span(s, m, rgb, opa, -1000000, 1000000);
}
