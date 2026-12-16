/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy HUD - the baked glyph atlas.
 * C port of ui_lvgl/font_atlas.cpp, gehee/kestrel-gnd (next, 8df3167),
 * GPL-3.0. The atlas data (airy_canopy_font_data.c) is Chakra Petch
 * SemiBold (SIL Open Font License 1.1, Copyright 2018 The Chakra Petch
 * Project Authors), baked by kestrel-gnd's tools at 40 px ink, 64 px cell,
 * baseline 48 - the GLES OSD's text metrics - and converted to C by
 * tools/airy_canopy_font_gen.py.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int pixels, cell_height, baseline, count;
    const uint32_t *codes;      /* ascending */
    const uint16_t *widths;     /* ink width of each glyph */
    const int32_t *advances;    /* in 64ths of a pixel */
    const uint32_t *offsets;    /* into ink, width * cell_height bytes each */
    const uint8_t *ink;
    const int16_t *kerning;     /* count * count, 64ths of a pixel */
} airy_canopy_font_t;

extern const airy_canopy_font_t airy_canopy_font;

/* Pen advance of a UTF-8 string, in atlas pixels (40 px type). */
float airy_canopy_font_advance(const char *text);
/* The string drawn flat into a fresh A8 bitmap of *width x cell_height
 * (width = advance + 6 rounded up to 16, as the GLES text texture).
 * Returns NULL for an empty or too long string; free() the result. */
uint8_t *airy_canopy_font_rasterize(const char *text, int *width, int *height);
