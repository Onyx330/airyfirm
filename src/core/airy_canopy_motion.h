/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy - how a wing comes and goes. The order and the times are
 * fpvOS's "link acquired" sweep (gehee/kestrel-gnd ui/canopy.hpp kLinkRuleUs,
 * kLinkShadeUs, kLinkAllUs and link_visual, next 8df3167): the frame arrives
 * from off the picture's edge, then what stands on it.
 *
 * Its GPU redraws the wing in every frame. Here that would be ~87 M ARM
 * instructions a frame, so the finished wing is moved instead: the ground
 * slides in from the edge, and the text comes from further away - a plane at
 * depth D + z is the same picture scaled about the vanishing point (the middle
 * of the picture) by D / (D + z). Both are one table walk a frame.
 *
 * The goggle has no alpha, so nothing fades: the text brightens on its dark
 * ground. The camera's picture is the FPGA's and is not touched. Pure C. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "airy_canopy_raster.h"

#define AIRY_CANOPY_IN_MS     420   /* kLinkAllUs */
#define AIRY_CANOPY_GROUND_MS 260   /* kLinkShadeUs */
#define AIRY_CANOPY_TEXT_MS   120   /* kLinkRuleUs: the text sets off when the frame stands */
#define AIRY_CANOPY_OUT_MS    280   /* leaving: the same path back, quicker */
#define AIRY_CANOPY_DEPTH_FROM 0.80f

/* One frame at `at` ms of the entrance (0 .. AIRY_CANOPY_IN_MS) into out, from the
 * two layers of the finished wing (airy_canopy_draw_layers); all three cover the
 * same region. cx, cy: the middle of the picture, in the surface's coordinates. */
void airy_canopy_motion_frame(airy_canopy_surface_t *out, const airy_canopy_surface_t *ground,
                              const airy_canopy_surface_t *text, bool left, float cx, float cy, float at);
