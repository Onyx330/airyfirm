#pragma once

/* AIRY Live Diagnostics: text formatting and placement (pure C).
 *
 * Data honesty: every field is the quantity the firmware actually has.
 *  - VLQ is the receiver's 0..8 link-quality level, not a percentage.
 *  - VTX temperature is the VTX-reported level 1..8, not degrees.
 *  - Latency Lock is a lock state, not a latency measurement.
 *  - Antenna values are raw receiver RSSI codes, not calibrated percent.
 *  - Analog RSSI is the raw GPADC reading in mV.
 *  - Fan is the commanded speed level, not measured RPM.
 *  - Video mode is the mode reported by the VTX, not a measured frame rate.
 * Missing or out-of-range values are printed as N/A. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/airy_settings.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AIRY_SRC_HDZERO = 0,
    AIRY_SRC_ANALOG, /* built-in / expansion analog receiver */
    AIRY_SRC_AV_IN,
    AIRY_SRC_HDMI_IN,
    AIRY_SRC_OTHER,
} airy_diag_source_t;

typedef struct {
    airy_diag_source_t source;

    /* HDZero receiver (DM5680 x2) */
    bool rx_valid[2];
    uint8_t rx_rssi[4];   /* raw codes: rx0 ant1, rx0 ant0, rx1 ant1, rx1 ant0 (OSD order) */
    int vlq;              /* 0..8, -1 unknown */
    bool llock;           /* g_latency_locked */
    uint8_t vtx_temp_raw; /* vtxTempInfo: bit7 valid, low nibble level */
    uint8_t rx_stat;      /* raw DM5680 status byte */
    char channel[12];     /* e.g. "R1"; empty = unknown */
    int bw_narrow;        /* 1 narrow, 0 wide, -1 unknown */
    int cam_mode;         /* video_resolution_t, -1 unknown */
    bool cam_43;
    bool cam_reported;    /* a VTX configuration packet has been parsed */

    /* analog */
    int analog_rssi_mv; /* -1 unknown */

    /* goggle */
    int goggle_temp_decic; /* 0.1 C from the NCT75 sensor, INT32_MIN unknown;
                            * set it through airy_diag_goggle_temp() */
    bool overheat;
    int fan_level; /* commanded level, -1 unknown */
    int input_mv;  /* -1 unknown */

    /* recording (read-only state) */
    bool sd_ready;
    bool rec_active;
    bool rec_ts;
    int bitrate_scale; /* setting enum, -1 unknown */
    long sd_free_mb;   /* -1 unknown */
} airy_diag_snapshot_t;

#define AIRY_DIAG_TEMP_UNKNOWN (-2147483647 - 1)

/* The NCT75 driver's read-error result (NCT_TEMP_READ_ERROR in
 * driver/nct75.h); asserted equal where both headers are visible. */
#define AIRY_DIAG_SENSOR_READ_ERROR (-1)

/* Maps a raw nct_read_temperature() value (0.1 C) to goggle_temp_decic:
 * the driver's read-error result and implausible values become
 * AIRY_DIAG_TEMP_UNKNOWN, which is printed as "GOGGLE N/A". */
int airy_diag_goggle_temp(int raw);

void airy_diag_snapshot_init(airy_diag_snapshot_t *s);

/* Fills out with newline-separated lines. Returns number of lines written.
 * Never writes past out_size; output is always NUL-terminated. */
int airy_diag_format(const airy_diag_snapshot_t *s, airy_diag_level_t level,
                     char *out, size_t out_size);

const char *airy_diag_video_mode_name(int cam_mode);

/* Corner placement for a box of box_w x box_h on a screen_w x screen_h OSD
 * layer. In 4:3 video the box is kept inside the 4:3 picture area. The
 * result is clamped so the whole box stays on screen with a safe margin. */
void airy_diag_origin(airy_diag_pos_t pos, int screen_w, int screen_h, bool is_43,
                      int box_w, int box_h, int *x, int *y);

/* Margins from the picture edge used by airy_diag_origin. The top band
 * also avoids the native top-row OSD icons at their default positions. */
#define AIRY_DIAG_MARGIN_X 24
#define AIRY_DIAG_MARGIN_TOP 72
#define AIRY_DIAG_MARGIN_BOTTOM 56

/* Minimum interval between overlay refreshes. Video is not tied to it. */
#define AIRY_DIAG_UPDATE_MS 250

/* Refresh gate: returns true (and records now_ms) only when diagnostics are
 * enabled and at least AIRY_DIAG_UPDATE_MS passed since the last refresh.
 * When disabled it never returns true, so no telemetry is sampled. */
bool airy_diag_due(bool enabled, uint32_t now_ms, uint32_t *last_ms);

#ifdef __cplusplus
}
#endif
