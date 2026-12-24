/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy HUD - projection.
 * C port of ui/canopy.hpp (canopy_frame, project_world, project, project_gain,
 * text_quad) from gehee/kestrel-gnd, branch next, commit 8df3167
 * (https://github.com/gehee/kestrel-gnd), GPL-3.0. Copyright of the original
 * design and projection belongs to the kestrel-gnd / fpvOS authors.
 *
 * Coordinates are the original 1200x620 Canopy mockup: x inward from the
 * panel's own screen edge, y down from the top of the 620 px frame.
 */
#pragma once
#include <stdbool.h>

typedef struct { float x, y; } airy_canopy_point_t;
typedef struct { airy_canopy_point_t p[4]; } airy_canopy_quad_t; /* TL TR BR BL */

/* ui/canopy.hpp constants */
#define AIRY_CANOPY_BLEED        60.0f
#define AIRY_CANOPY_SLANT_RAD    0.05934f   /* 3.4 degrees */
#define AIRY_CANOPY_DROP         12.0f
#define AIRY_CANOPY_TEXT_BIG     0.185f
#define AIRY_CANOPY_TEXT_UNIT    0.082f
#define AIRY_CANOPY_TEXT_SMALL   0.055f
#define AIRY_CANOPY_TEXT_ROW     0.061f   /* upstream 0.058 */
#define AIRY_CANOPY_TEXT_LABEL   0.050f   /* upstream 0.040: 7 px capitals at 720 lines */
#define AIRY_CANOPY_TEXT_STATE   0.125f
#define AIRY_CANOPY_FONT_PIXELS  40
#define AIRY_CANOPY_CELL_HEIGHT  64
#define AIRY_CANOPY_BASELINE     48
#define AIRY_CANOPY_FRAME_END    252.0f

/* canopy::CanopyFrame */
typedef struct {
    float sd;        /* the UI scale */
    float UX, U;     /* one mockup column, one mockup row (frustum units) */
    float LX, RX;    /* the screen edges */
    float BY;        /* the bottom */
} airy_canopy_frame_t;

airy_canopy_frame_t airy_canopy_frame(float frustum_w, float frustum_h,
                                      float overscan, float s, float depth);
airy_canopy_frame_t airy_canopy_screen_frame(int width, int height, float s);
float airy_canopy_frame_my(const airy_canopy_frame_t *f, float y);
float airy_canopy_frame_lxo(const airy_canopy_frame_t *f, float x);
float airy_canopy_frame_rxo(const airy_canopy_frame_t *f, float x);

/* World (frustum) coordinates -> screen pixels, with the panel's slant and yaw. */
airy_canopy_point_t airy_canopy_project_world(int width, int height, bool left,
                                              float x, float y, float s, bool slant);
/* Mockup coordinates -> screen pixels (canopy::project). */
airy_canopy_point_t airy_canopy_project(int width, int height, bool left,
                                        float x, float y, float s);
/* Perspective magnification at a mockup point (canopy::project_gain takes
 * world coordinates; this one takes mockup coordinates). */
float airy_canopy_project_gain(int width, int height, bool left,
                               float x, float y, float s);
/* canopy::text_quad: the projected corners (TL TR BR BL) of a text bitmap of
 * bitmap_width cell pixels, its pen advance `advance`, at mockup (x, y) - y the
 * bottom of the 64 px glyph cell - and size `scale` (world units per cell). */
airy_canopy_quad_t airy_canopy_text_quad(int width, int height, bool left,
                                         float x, float y, float scale,
                                         float bitmap_width, float advance,
                                         bool right_align, float s, bool slant);

/* Compatibility names used by earlier V4 code. */
#define airy_canopy_project_design airy_canopy_project
#define airy_canopy_project_gain_design airy_canopy_project_gain
