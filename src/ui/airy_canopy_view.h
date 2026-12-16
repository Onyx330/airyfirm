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
void airy_canopy_view_hide(void);
/* The wing's last drawn canvas: region and pixels (0xAARRGGBB); false when it
 * is not on screen. For collision tests against the FC OSD. */
bool airy_canopy_view_wing(int layer, bool left, int *x, int *y, int *w, int *h,
                           const uint32_t **pixels);
void airy_canopy_view_hide_wing(int layer, bool left);
/* Repaints so far (tests, gdb). */
uint32_t airy_canopy_view_renders(void);
