/* SPDX-License-Identifier: GPL-3.0-only
 *
 * C port of FontAtlas::advance / FontAtlas::rasterize, ui_lvgl/font_atlas.cpp,
 * gehee/kestrel-gnd (next, 8df3167), GPL-3.0.
 */
#include "airy_canopy_font.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAX_GLYPHS 128

static int glyph_index(uint32_t code) {
    const airy_canopy_font_t *f = &airy_canopy_font;
    int lo = 0, hi = f->count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (f->codes[mid] == code) return mid;
        if (f->codes[mid] < code) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

/* UTF-8 to glyph indices; anything unknown or malformed is '?'. */
static int indices(const char *text, int *out, int most) {
    const int fallback = glyph_index('?');
    int n = 0;
    const size_t len = strlen(text);
    if (len > 256 || fallback < 0) return -1;
    for (size_t i = 0; i < len && n < most;) {
        uint32_t c = (uint8_t)text[i++];
        int remaining = 0;
        if (c >= 0xc2 && c <= 0xdf) { remaining = 1; c &= 0x1f; }
        else if (c >= 0xe0 && c <= 0xef) { remaining = 2; c &= 0x0f; }
        else if (c >= 0xf0 && c <= 0xf4) { remaining = 3; c &= 7; }
        else if (c >= 0x80) c = '?';
        for (int k = 0; k < remaining; ++k) {
            if (i == len || ((uint8_t)text[i] & 0xc0) != 0x80) { c = '?'; break; }
            c = (c << 6) | ((uint8_t)text[i++] & 0x3f);
        }
        const int g = glyph_index(c);
        out[n++] = g < 0 ? fallback : g;
    }
    return n;
}

static int64_t advance64(const int *g, int n) {
    const airy_canopy_font_t *f = &airy_canopy_font;
    int64_t width = 0;
    for (int i = 0; i < n; ++i) {
        width += f->advances[g[i]];
        if (i + 1 < n) width += f->kerning[(size_t)g[i] * f->count + g[i + 1]];
    }
    return width < 0 ? 0 : width;
}

float airy_canopy_font_advance(const char *text) {
    int g[MAX_GLYPHS];
    const int n = text ? indices(text, g, MAX_GLYPHS) : -1;
    if (n <= 0) return 0;
    return (float)advance64(g, n) / 64;
}

static inline int round_half_up(float x) {
    const int r = (int)x;
    return r + (x >= (float)r + 0.5f);
}

uint8_t *airy_canopy_font_rasterize(const char *text, int *width_out, int *height_out) {
    const airy_canopy_font_t *f = &airy_canopy_font;
    int g[MAX_GLYPHS];
    const int n = text ? indices(text, g, MAX_GLYPHS) : -1;
    if (n <= 0) return NULL;
    const int width = ((int)ceilf((float)advance64(g, n) / 64 + 6) + 15) & ~15;
    if (width < 1 || width > 4096) return NULL;
    uint8_t *out = calloc((size_t)width * f->cell_height, 1);
    if (!out) return NULL;
    int64_t cursor = 0;
    for (int i = 0; i < n; ++i) {
        const int gi = g[i];
        const int gw = f->widths[gi];
        const float position = (float)cursor / 64;
        const int x0 = (int)floorf(position);
        const float fraction = position - x0;
        for (int d = 0; d < 2; ++d) {
            const float weight = d ? fraction : 1 - fraction;
            int first = -(x0 + d), last = width - (x0 + d);
            if (first < 0) first = 0;
            if (last > gw) last = gw;
            for (int y = 0; y < f->cell_height; ++y) {
                const uint8_t *ink = f->ink + f->offsets[gi] + (size_t)y * gw;
                uint8_t *row = out + (size_t)y * width;
                const int shift = x0 + d;
                for (int x = first; x < last; ++x) {
                    const int v = row[shift + x] + round_half_up((float)ink[x] * weight);
                    row[shift + x] = (uint8_t)(v > 255 ? 255 : v);
                }
            }
        }
        cursor += f->advances[gi];
        if (i + 1 < n) cursor += f->kerning[(size_t)gi * f->count + g[i + 1]];
    }
    *width_out = width;
    *height_out = f->cell_height;
    return out;
}
