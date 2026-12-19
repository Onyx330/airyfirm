/* AIRYFIRM V4 phase 3 - flight controller telemetry read from the FC's own OSD.
 *
 * The HDZero VTX forwards the flight controller's MSP DisplayPort OSD to the
 * goggle as a 50x18 glyph grid, plus a configuration packet (camera mode, FC
 * variant, VTX state). No typed telemetry (voltage, current, arm state...)
 * reaches the goggle. The only source is therefore the characters the FC
 * itself draws, and this module reads them the way a pilot does: each
 * Betaflight element carries a symbol of its own (osd_symbols.h), so a
 * reading is found by its anchor symbol wherever the element was placed.
 *
 * Rules (nothing is invented):
 *  - Betaflight only (FC variant "BTFL"). Other variants draw other glyph
 *    sets: unsupported, nothing is read.
 *  - A reading needs its anchor symbol, a well-formed number and a plausible
 *    range. Two different readings for one field: ambiguous, not used.
 *  - Elements blink on warnings: a reading missing from one grid is held for
 *    AIRY_FC_HOLD_MS, then dropped.
 *  - The grid itself must be fresh (AIRY_FC_FRESH_MS since the last DisplayPort
 *    update); a stale grid marks every reading stale.
 *  - Warnings: the Betaflight warning texts of osd_warnings.c that matter in
 *    flight are read so the Canopy can show them when Betaflight's own OSD
 *    is hidden (phase 4); LOW BATTERY / LAND NOW stay in batt_alert.
 *  - Arm state: only "DISARMED" (Betaflight's DISARMED element) is read.
 *    ARMED is never asserted - its absence proves nothing.
 *
 * Formats follow Betaflight 4.5.3 src/main/osd/osd_elements.c.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define AIRY_FC_HOLD_MS 1500
#define AIRY_FC_FRESH_MS 2000
#define AIRY_FC_STILL_MS 5000
#define AIRY_FC_SCREEN_TEXT 8    /* letters/digits that make a text-only grid a Betaflight screen */

/* Betaflight 4.5.3 src/main/drivers/osd_symbols.h */
#define BF_SYM_RSSI 0x01
#define BF_SYM_THR 0x04
#define BF_SYM_VOLT 0x06
#define BF_SYM_MAH 0x07
#define BF_SYM_M 0x0C
#define BF_SYM_C 0x0E
#define BF_SYM_FT 0x0F
#define BF_SYM_HOMEFLAG 0x11
#define BF_SYM_SAT_L 0x1E
#define BF_SYM_SAT_R 0x1F
#define BF_SYM_SPEED 0x70
#define BF_SYM_TEMPERATURE 0x7A
#define BF_SYM_LINK_QUALITY 0x7B
#define BF_SYM_KM 0x7D
#define BF_SYM_MILES 0x7E
#define BF_SYM_ALTITUDE 0x7F
#define BF_SYM_BATT_FULL 0x90
#define BF_SYM_MAIN_BATT 0x97
#define BF_SYM_AMP 0x9A
#define BF_SYM_ON_M 0x9B
#define BF_SYM_FLY_M 0x9C
#define BF_SYM_MPH 0x9D
#define BF_SYM_KPH 0x9E

typedef struct {
    bool have;      /* a value is known (now or held) */
    float value;
    uint64_t at;    /* when it was last read from the grid */
} airy_fc_value_t;

enum { AIRY_FC_UNSUPPORTED = -2, AIRY_FC_NO_GRID = -1 };

typedef struct {
    int status;            /* AIRY_FC_UNSUPPORTED, AIRY_FC_NO_GRID, or 0 */
    bool fresh;            /* the grid was updated within AIRY_FC_FRESH_MS */
    airy_fc_value_t cell_v, pack_v, amps, mah, rssi_pct, lq_pct, alt_m, speed_kmh, sats, fly_s;
    bool have_mode; char mode[6]; uint64_t mode_at;
    bool disarmed; uint64_t disarmed_at;     /* "DISARMED" seen */
    int batt_alert; uint64_t alert_at;       /* 1 LOW BATTERY, 2 LAND NOW */
    uint32_t ambiguous;                      /* readings rejected as ambiguous so far */
    float sag_avg; uint64_t sag_at;          /* kestrel-gnd CellSag: the cell's 10 s average */
    /* Phase 4 */
    airy_fc_value_t dist_m;                  /* home distance (OSD_HOME_DIST) */
    bool have_vtx_pwr; char vtx_pwr[8]; uint64_t vtx_pwr_at;  /* OSD_VTX_CHANNEL power label */
    bool vtx_pit;                            /* that element's 'P' (pit mode) */
    int warn_level; char warn[16]; uint64_t warn_at;          /* Betaflight warning, 1 warn 2 crit */
    /* Betaflight's own full screens: the stick menu (CMS), the post-flight
     * statistics, the boot screen. Betaflight clears the screen for them and
     * draws text only, none of the live elements. The Canopy cannot read
     * them, so Betaflight's OSD must stay visible while one is up. */
    bool fc_screen; uint64_t fc_screen_at;
    /* The VTX keeps resending the last rows it has after the FC goes silent
     * (hdzero-vtx msp_task: osd_ready is never cleared), so packets say
     * nothing about the FC. A live screen changes (timers, current): one that
     * has not for AIRY_FC_STILL_MS may be a dead FC's, and is not trusted. */
    bool still; uint32_t grid_hash; uint64_t changed_at;
} airy_fc_telem_t;

void airy_fc_telem_reset(airy_fc_telem_t *t);
/* kestrel-gnd ui/hud_battery.cpp: cell_level (3.30 V empty, 4.20 V full) and
 * the SAG track's level (the cell under its own 10 s average, 0.5 V full). */
float airy_fc_cell_level(float cell_v);
float airy_fc_sag_level(const airy_fc_telem_t *t);
/* Reads one grid (rows x cols glyph codes, row-major). variant: the FC
 * variant from the VTX configuration packet (4 chars, may be unterminated).
 * grid_at: when the grid last changed through DisplayPort; now: same clock. */
void airy_fc_osd_parse(const uint16_t *cells, int rows, int cols, const char *variant,
                       uint64_t grid_at, uint64_t now, airy_fc_telem_t *t);
