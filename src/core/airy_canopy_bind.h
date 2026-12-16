/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM Canopy HUD - what the wings say, from readings AIRYFIRM can
 * actually make on an HDZero BoxPro. Nothing is invented: a reading that is
 * not measured, reported or configured is drawn as "--" or left out, as the
 * kestrel-gnd Canopy does for a missing one.
 *
 *   left wing, the aircraft: no typed FC telemetry reaches the goggle; the
 *     figures, tracks, mode and DISARMED come from Betaflight's own OSD glyphs
 *     (airy_fc_osd), "--" / empty when not read; REC is the DVR's own state;
 *     the second row is the goggle's own sensors.
 *   right wing, the links: DLQ (worst of the two receivers, receiver
 *     reported), VLQ (0..8), the configured channel, the video mode the VTX
 *     reported. Live video Mbps and latency have no validated source: "--".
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
