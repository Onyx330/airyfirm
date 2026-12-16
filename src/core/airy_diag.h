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
 *  - RX Mbps is unavailable: the receiver interface exposes no video byte counter.
 *  - DVR BR is a recording configuration preset, not measured RF/payload bitrate.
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
    int channel_mhz; /* configured table lookup, 0 unknown */
    bool record_osd, fan_auto;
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

/* Flight-controller OSD occupancy (AIRYFIRM V0.6.1, AF-04).
 * cells points at a rows x cols character map in the layout of
 * msp_displayport's fc_osd[HD_VMAX][HD_HMAX]; 0x00 and 0x20 are empty.
 * Cell (r, c) is drawn at (off_x + c * cell_w, off_y + r * cell_h) on the
 * layer, exactly as osd.c fc_osd_init() places the glyph images. */
typedef struct {
    const uint16_t *cells;
    int rows, cols;
    int cell_w, cell_h;
    int off_x, off_y;
} airy_fc_grid_t;

/* Number of non-empty FC OSD cells whose glyph rectangle intersects the
 * box (x, y, w, h). 0 when grid or grid->cells is NULL. */
int airy_diag_fc_overlap(const airy_fc_grid_t *grid, int x, int y, int w, int h);

typedef enum {
    AIRY_PLACE_PREFERRED = 0, /* the user's corner is free */
    AIRY_PLACE_MOVED,         /* moved to the nearest free spot */
    AIRY_PLACE_NONE,          /* no free spot for this box size */
} airy_place_t;

/* Overlap-avoiding placement. Starts from airy_diag_origin(pos, ...). If
 * that box covers FC OSD glyphs, keeps the current position (cur_x, cur_y)
 * when it is still free (no jumping), otherwise searches the margin band
 * (inside the picture area, outside the centre keep-out where the
 * crosshair and FC warnings live) for the free spot nearest to the user's
 * corner. Returns AIRY_PLACE_NONE, with x and y set to the corner origin,
 * when every candidate covers FC glyphs. Deterministic; no allocation. */
airy_place_t airy_diag_place(airy_diag_pos_t pos, int screen_w, int screen_h, bool is_43,
                             int box_w, int box_h, const airy_fc_grid_t *grid,
                             bool have_cur, int cur_x, int cur_y, int *x, int *y);

/* Centre keep-out used by airy_diag_place, in percent of the layer size:
 * the box never enters the middle 40% x 40% of the screen. */
#define AIRY_DIAG_KEEPOUT_PCT 30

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
