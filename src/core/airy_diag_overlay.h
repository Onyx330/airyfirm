#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <lvgl/lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Read-only diagnostics label on the goggle OSD layer (one per resolution).
 * It never takes input focus and never touches the FC DisplayPort grid. */
void airy_diag_overlay_init(lv_obj_t *layer_hd, int hd_w, int hd_h,
                            lv_obj_t *layer_fhd, int fhd_w, int fhd_h);

/* Called from the existing OSD update loop. Does nothing (no sampling, no
 * redraw) while diagnostics are Off; otherwise refreshes at most every
 * AIRY_DIAG_UPDATE_MS from cached globals (no I2C, no file I/O). */
void airy_diag_overlay_update(uint8_t is_fhd, bool osd_visible);

/* Hide immediately (e.g. element-position preview, settings turned Off). */
void airy_diag_overlay_hide(void);

/* Settings changed: re-place and refresh on the next update. */
void airy_diag_overlay_invalidate(void);
/* Whether the Canopy is on the centred 4:3 area now (its own setting). */
bool airy_canopy_ratio43(void);

/* Placement of the panel relative to the flight-controller OSD. */
typedef enum {
    AIRY_DIAG_STATE_NORMAL = 0, /* at the user's corner, full detail */
    AIRY_DIAG_STATE_MOVED,      /* moved to the nearest spot free of FC OSD glyphs */
    AIRY_DIAG_STATE_REDUCED,    /* fewer lines so that it fits a free spot */
    AIRY_DIAG_STATE_YIELDED,    /* hidden: no free spot, the FC OSD has priority */
} airy_diag_state_t;

airy_diag_state_t airy_diag_overlay_state(void);

/* Number of telemetry snapshots taken (for tests / overhead logging). */
uint32_t airy_diag_overlay_sample_count(void);

#ifdef __cplusplus
}
#endif
