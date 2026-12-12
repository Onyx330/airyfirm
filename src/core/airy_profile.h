#pragma once

/* AIRY Profiles: goggle-native OSD visibility presets.
 *
 * Profiles only decide which of the goggle's own OSD elements
 * (osd_goggle_element_e) are drawn. They never write the user's stored
 * per-element settings, never touch the flight controller's DisplayPort
 * OSD, RF channel, VTX power, bandwidth, source, DVR, fans or FPGA.
 * Custom = exactly the original Ripples per-element Show settings, so
 * switching back to Custom restores the user's layout unchanged. Element
 * positions (4:3 and 16:9) always come from the user's stored layout. */

#include <stdbool.h>

#include "core/airy_settings.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AIRY_VIS_HIDE = 0,
    AIRY_VIS_SHOW,
    /* Shown only while its battery warning is active
     * (see airy_warning_element_visible). */
    AIRY_VIS_WARN_ONLY,
} airy_vis_t;

/* element: an osd_goggle_element_e value. user_show: the stored
 * per-element Show setting (used verbatim by the Custom profile). */
airy_vis_t airy_profile_visibility(airy_profile_t profile, int element, bool user_show);

/* Elements that carry a safety warning. No preset may hide them. */
bool airy_profile_is_critical(int element);

/* Final visibility of a goggle element that can carry a power or thermal
 * warning (AIRYFIRM V0.6.1). Critical warnings win over every display
 * preference: profile presets, the per-element Show toggle and the
 * centre-press OSD on/off toggle.
 *
 *  - Critical warning elements (low-battery icon, VRX overheat icon) are
 *    shown exactly while their warning is active, in every profile.
 *  - Battery voltage is shown when the profile shows it, and also whenever
 *    a battery warning is active, even if the profile or the user hides
 *    it. A hidden OSD (centre press) is overridden at the critical stage.
 *  - Every other element: profile visibility and the OSD toggle.
 *
 * warning_active:   the firmware's own warning for this element is active
 *                   (battery low / gradual stage >= slow / overheat).
 * warning_critical: the most severe stage (non-gradual low battery, or the
 *                   gradual critical stage). */
bool airy_warning_element_visible(airy_profile_t profile, int element, bool user_show,
                                  bool osd_visible, bool warning_active, bool warning_critical);

const char *airy_profile_name(airy_profile_t profile);

#ifdef __cplusplus
}
#endif
