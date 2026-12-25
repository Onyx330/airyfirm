/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy HUD - LVGL glue. Each wing is one transparent canvas over
 * the OSD layer, painted by the software Canopy renderer (core/airy_canopy_hud)
 * only when what it shows changes.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <lvgl/lvgl.h>
#include "core/airy_canopy_hud.h"

void airy_canopy_view_init(lv_obj_t *layer_hd, int hd_w, int hd_h,
                           lv_obj_t *layer_fhd, int fhd_w, int fhd_h);

/* Shows the wings on display layer `layer` (0 HD, 1 FHD) and hides the other
 * layer's. ratio43: lay the wings out over the centred 4:3 picture. */
void airy_canopy_view_show(int layer, bool ratio43,
                           const airy_canopy_panel_t *left, bool show_left,
                           const airy_canopy_panel_t *right, bool show_right,
                           float scale, uint8_t opacity_left, uint8_t opacity_right);
/* The wings leave the way they came (airy_canopy_motion.h). Call as often as you like. */
void airy_canopy_view_hide(void);
/* Gone at once: another screen, another layer. */
void airy_canopy_view_drop(void);
/* Every turn of the UI loop: the next frame of a wing on the move. True when
 * one has just arrived. */
bool airy_canopy_view_tick(void);
/* In its place, not on its way in or out: only then does it stand in for
 * Betaflight's telemetry and the goggle's REC sign. */
bool airy_canopy_view_settled(int layer, bool left);
/* Where the wing stands or is arriving: region and pixels (0xAARRGGBB); false
 * when it is not on screen or on its way out. For collision tests against the FC OSD. */
bool airy_canopy_view_wing(int layer, bool left, int *x, int *y, int *w, int *h,
                           const uint32_t **pixels);
void airy_canopy_view_hide_wing(int layer, bool left);
/* Repaints so far (tests, gdb). */
uint32_t airy_canopy_view_renders(void);
