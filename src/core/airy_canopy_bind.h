/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy HUD - what the wings say, laid out as kestrel-gnd's
 * default Canopy (canopy_slots.cpp default_layout). A reading AIRYFIRM can
 * measure, read or that is configured is drawn as is; one it cannot measure
 * is not there: no empty bar, no placeholder, never an estimate.
 *
 *   left wing, the aircraft: cell V, amps, CELL / SAG, Betaflight's warning
 *     or DISARMED, flight mode, the pack of several cells - all read from Betaflight's own OSD
 *     glyphs (airy_fc_osd); the goggle's temperature and supply (sensors).
 *   right wing, this flight and the links: flight time and mAh drawn, RC LQ
 *     or RSSI (Betaflight), DLQ (receiver) or VLQ (goggle), the tuned channel, the VTX
 *     power label (Betaflight's VTX element), the VTX's temperature level
 *     0..8 (not degrees), the camera mode the VTX reported.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "airy_canopy_hud.h"
#include "airy_diag.h"
#include "airy_fc_osd.h"
#include "airy_metrics.h"

/* fc: what airy_fc_osd read from the flight controller's own OSD (phase 3),
 * or NULL. Its readings fill the aircraft's wing; without them it says "FC N/A". */
void airy_canopy_bind(const airy_diag_snapshot_t *s, const airy_metrics_t *m,
                      const airy_fc_telem_t *fc, uint64_t now_ms,
                      airy_canopy_panel_t *left, airy_canopy_panel_t *right);
