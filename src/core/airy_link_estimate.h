/* AIRYFIRM V4 phase 4 - estimates for what the goggle cannot measure.
 *
 * NOT SHOWN since the final demo build: on screen even a "~" figure reads as a
 * measurement. Kept, with its tests, as the record of the models.
 *
 * The HDZero link gives the goggle no bitrate, no latency, no TX power, no
 * SNR and only a coarse VTX temperature level. fpvOS shows all of them, so
 * the Canopy shows an ESTIMATE where a model with a stated source exists,
 * and every estimate is drawn with a leading "~" so it is never read as a
 * measurement. Each model below names its source; none uses DVR bitrate,
 * Latency Lock or the nominal mode as a measured value.
 *
 *   latency  1 frame period + 3 ms. HDZero publishes 14.1 ms glass-to-glass
 *            at 90 fps (hd-zero.com "Fixed Low Latency") and < 3 ms for the
 *            goggle side; 1000/90 + 3 = 14.1. HDZero latency is fixed (does
 *            not depend on the signal), so the model follows the frame rate
 *            the VTX reports. Not a measurement.
 *   Mbps     none. No received-byte or packet counter is reachable from the
 *            goggle (docs/AIRYFIRM_V4_PHASE5_RX_MBPS_TR.md) and no official
 *            figure exists, so the Canopy shows "Mbps N/A".
 *   dB       relative signal margin from the DM5680 raw RSSI code (higher
 *            code = weaker; the stock antenna bars step every 0x20 codes),
 *            6 dB per bar step, 0 dB at the 1-bar threshold. Uncalibrated:
 *            a margin indicator, not dBm and not SNR.
 *   VTX C    the VTX's temperature level (0..8) mapped back to the range
 *            hdzero-vtx get_tx_data_5680() encodes it from (non Freestyle-V2
 *            boards: temperature_level() >> 1); the middle of the range.
 *            Freestyle V2 uses a hotter ladder and reads lower than true.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* The frame rate in a mode name such as "540p90" or "1080p30"; 0 if none. */
int airy_est_mode_fps(const char *mode_name);
/* Estimated glass-to-glass latency in whole ms for a frame rate; -1 if fps <= 0. */
int airy_est_latency_ms(int fps);
/* Relative signal margin in dB for a raw DM5680 RSSI code (0..30). */
int airy_est_margin_db(uint8_t raw);
/* VTX temperature estimate from the vtxTempInfo byte (bit 7 valid, bit 6
 * heat protection, low nibble level). Returns false when not reported.
 * *celsius: the estimate; *at_least: the top level (true temperature may be
 * higher); *heat_protect: the VTX has cut its power for heat. */
bool airy_est_vtx_temp(uint8_t info, int *celsius, bool *at_least, bool *heat_protect);
