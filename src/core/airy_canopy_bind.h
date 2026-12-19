/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy HUD - what the wings say, laid out as kestrel-gnd's
 * default Canopy (canopy_slots.cpp default_layout). A reading AIRYFIRM can
 * measure, read or that is configured is drawn as is; one it cannot measure
 * is either an ESTIMATE from a model with a stated source (airy_link_estimate.h),
 * always written with a leading "~", or "--" / left out.
 *
 *   left wing, the aircraft: cell V, amps, CELL / SAG, Betaflight's warning
 *     or DISARMED, flight mode and timer - all read from Betaflight's own OSD
 *     glyphs (airy_fc_osd); the goggle's temperature and supply.
 *   right wing, the links: speed and home distance (Betaflight, GPS), the
 *     link's dB (~, from raw RSSI), RC LQ (Betaflight), VIDEO (receiver VLQ),
 *     "VTX <MHz> * <mW> * ~<C>" (configured channel, Betaflight's VTX
 *     element, VTX temperature level), "Mbps N/A * ~ms * <mode>" (ms an estimate,
 *     the mode the VTX reported).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "airy_canopy_hud.h"
#include "airy_diag.h"
#include "airy_fc_osd.h"
#include "airy_metrics.h"

/* fc: what airy_fc_osd read from the flight controller's own OSD (phase 3),
 * or NULL. Its readings fill the aircraft's wing; without them it is "--". */
void airy_canopy_bind(const airy_diag_snapshot_t *s, const airy_metrics_t *m,
                      const airy_fc_telem_t *fc, uint64_t now_ms,
                      airy_canopy_panel_t *left, airy_canopy_panel_t *right);
