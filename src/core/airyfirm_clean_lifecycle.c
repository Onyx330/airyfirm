#include "airyfirm_clean_lifecycle.h"

bool airyfirm_clean_session_start(airyfirm_clean_session_t *session,
                                  bool sd_ready, airyfirm_osd_apply_fn apply,
                                  void *context) {
    if (!session || !sd_ready || !apply || session->active)
        return false;
    apply(false, context);
    session->active = true;
    return true;
}

bool airyfirm_clean_session_stop(airyfirm_clean_session_t *session,
                                 bool legacy_osd, airyfirm_osd_apply_fn apply,
                                 void *context) {
    if (!session || !session->active || !apply)
        return false;
    session->active = false;
    apply(legacy_osd, context);
    return true;
}
