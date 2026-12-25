/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy HUD - one wing, drawn in software.
 * C port of HudView::panel and HudView::track (ui_lvgl/hud_view.cpp) and of
 * the content model of ui/canopy_slots.hpp, gehee/kestrel-gnd (branch next,
 * commit 8df3167), GPL-3.0. The geometry, sizes and draw order are the
 * original's; only the palette is AIRYFIRM's.
 *
 * The engine never decides what is shown: the caller fills a panel with
 * words and levels from readings it has verified, and leaves unknown
 * readings out (or "--").
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "airy_canopy_raster.h"

#define AIRY_CANOPY_FIGURES 3
#define AIRY_CANOPY_TRACKS 2
#define AIRY_CANOPY_ROWS 2
#define AIRY_CANOPY_PARTS 6
#define AIRY_CANOPY_SEGS_MAIN 20
#define AIRY_CANOPY_SEGS_THIN 12

typedef struct {
    bool shown, known;
    char value[16], unit[8];
    uint8_t alert;            /* 1 warn, 2 crit */
    bool blink, stale;
} airy_canopy_figure_t;

typedef struct {
    bool shown;
    char label[12];
    float level;              /* 0..1 */
    uint8_t segments;         /* 20 or 12 */
    bool accent;              /* accent colour rather than the data colour */
    uint8_t alert, link_alert;
    bool blink, stale;
} airy_canopy_track_t;

enum { AIRY_CANOPY_PART_TEXT, AIRY_CANOPY_PART_BULLET, AIRY_CANOPY_PART_ICON };
enum { AIRY_CANOPY_ICON_NONE, AIRY_CANOPY_ICON_DRONE, AIRY_CANOPY_ICON_GOGGLES,
       AIRY_CANOPY_ICON_DISTANCE };

typedef struct {
    uint8_t kind, icon, alert, gap;   /* gap: tenths of the row gap before it */
    char text[40];
} airy_canopy_part_t;

typedef struct {
    bool shown;
    uint8_t icon, nparts;
    airy_canopy_part_t parts[AIRY_CANOPY_PARTS];
} airy_canopy_row_t;

typedef struct {
    bool visible;
    float dim, block, shade, rule, rail_dim, state_opacity; /* 1 at rest */
    airy_canopy_figure_t figures[AIRY_CANOPY_FIGURES];
    airy_canopy_track_t tracks[AIRY_CANOPY_TRACKS];
    airy_canopy_row_t rows[AIRY_CANOPY_ROWS];
    char state[16];           /* the word on the top rail, "" none */
    bool armed;
    uint8_t state_alert;
    bool recording, rec_dot;  /* left wing only */
    char rec_failed[24];
    float arm_front;          /* canopy::arm_front: accent where x < front */
} airy_canopy_panel_t;

typedef struct {
    uint32_t text, accent, data, ground, quiet, warn, crit;   /* 0xRRGGBB */
} airy_canopy_theme_t;

/* AIRYFIRM: white type, red accent, black ground. */
extern const airy_canopy_theme_t airy_canopy_theme_airy;

void airy_canopy_panel_init(airy_canopy_panel_t *p);

/* Where a wing lands (canopy_wedge.hpp canopy_wing_region): its screen
 * rectangle, clamped to its half of the screen. */
void airy_canopy_wing_region(int width, int height, bool left, float s,
                             int *x, int *y, int *w, int *h);

/* Draws a wing into surface s (which should be that wing's region, cleared).
 * width/height: the screen it is projected for; scale: UI scale (1 = 1.0x). */
void airy_canopy_draw_panel(airy_canopy_surface_t *s, int width, int height, float scale,
                            bool left, const airy_canopy_panel_t *p,
                            const airy_canopy_theme_t *th);

/* The same picture in two layers, for the entrance (airy_canopy_motion.h): the
 * ground with its rails, finished for the display, and what stands on it, on a
 * cleared surface with its own alpha. */
enum { AIRY_CANOPY_LAYER_GROUND = 1, AIRY_CANOPY_LAYER_TEXT = 2, AIRY_CANOPY_LAYER_ALL = 3 };
void airy_canopy_draw_layers(airy_canopy_surface_t *s, int width, int height, float scale,
                             bool left, const airy_canopy_panel_t *p,
                             const airy_canopy_theme_t *th, int layers);

/* Flat text in the Canopy face (boot screen): its width, and drawing it with
 * its baseline at y, `pixels` tall type, colour 0xRRGGBB. */
float airy_canopy_flat_text_width(const char *text, float pixels);
void airy_canopy_draw_flat_text(airy_canopy_surface_t *s, const char *text, float x, float baseline,
                                float pixels, uint32_t rgb, float opa);

/* Releases the cached ground and text masks. */
void airy_canopy_hud_release(void);
/* Quad coverage masks made so far (cache misses); a steady panel makes none. */
uint32_t airy_canopy_hud_quad_rasterizations(void);
/* Text strings warped so far (the rest came from the cache). */
uint32_t airy_canopy_hud_text_rasterizations(void);
