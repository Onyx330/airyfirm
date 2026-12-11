#pragma once

#include <stdbool.h>

typedef void (*airyfirm_osd_apply_fn)(bool enabled, void *context);

typedef struct {
    bool active;
} airyfirm_clean_session_t;

/* Idempotent clean OSD transition ownership. The recorder and live video
 * startup remain in the existing DVR code. */
bool airyfirm_clean_session_start(airyfirm_clean_session_t *session,
                                  bool sd_ready, airyfirm_osd_apply_fn apply,
                                  void *context);
bool airyfirm_clean_session_stop(airyfirm_clean_session_t *session,
                                 bool legacy_osd, airyfirm_osd_apply_fn apply,
                                 void *context);
