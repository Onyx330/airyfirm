#include "core/airy_profile.h"

#include "core/settings.h"

static const char *const profile_names[AIRY_PROFILE_COUNT] = {
    "Freestyle", "Race", "Clean", "Custom", "AIRY CANOPY"};

const char *airy_profile_name(airy_profile_t profile) {
    if (profile < 0 || profile >= AIRY_PROFILE_COUNT)
        return "Custom";
    return profile_names[profile];
}

bool airy_profile_is_critical(int element) {
    switch (element) {
    case OSD_GOGGLE_BATTERY_LOW: /* low-battery warning icon */
    case OSD_GOGGLE_VRX_TEMP:    /* goggle overheat warning (only drawn when overheating) */
        return true;
    default:
        return false;
    }
}

/* Preset tables. Only elements the firmware actually draws are listed. */
static airy_vis_t preset(airy_profile_t profile, int element) {
    switch (profile) {
    case AIRY_PROFILE_FREESTYLE:
        switch (element) {
        case OSD_GOGGLE_VLQ:
        case OSD_GOGGLE_VTX_TEMP:
        case OSD_GOGGLE_BATTERY_VOLTAGE:
        case OSD_GOGGLE_SD_REC:
            return AIRY_VIS_SHOW;
        default:
            return AIRY_VIS_HIDE;
        }
    case AIRY_PROFILE_RACE:
        switch (element) {
        case OSD_GOGGLE_VLQ:
        case OSD_GOGGLE_LATENCY_LOCK:
        case OSD_GOGGLE_VTX_TEMP:
        case OSD_GOGGLE_BATTERY_VOLTAGE:
        case OSD_GOGGLE_CHANNEL:
        case OSD_GOGGLE_ANT0:
        case OSD_GOGGLE_ANT1:
        case OSD_GOGGLE_ANT2:
        case OSD_GOGGLE_ANT3:
        case OSD_GOGGLE_ANALOG_RSSI:
        case OSD_GOGGLE_SD_REC:
            return AIRY_VIS_SHOW;
        default:
            return AIRY_VIS_HIDE;
        }
    case AIRY_PROFILE_CANOPY:
        return AIRY_VIS_HIDE; /* Preserve critical warnings; Canopy draws its own read-only HUD. */
    case AIRY_PROFILE_CLEAN:
        /* Voltage stays available while a battery warning is active. */
        return element == OSD_GOGGLE_BATTERY_VOLTAGE ? AIRY_VIS_WARN_ONLY : AIRY_VIS_HIDE;
    default:
        return AIRY_VIS_HIDE;
    }
}

airy_vis_t airy_profile_visibility(airy_profile_t profile, int element, bool user_show) {
    if (element < 0 || element >= OSD_GOGGLE_NUM)
        return AIRY_VIS_HIDE;
    /* Warning icons are never hidden by a preference, Custom included. */
    if (airy_profile_is_critical(element))
        return AIRY_VIS_SHOW;
    if (profile < 0 || profile >= AIRY_PROFILE_COUNT || profile == AIRY_PROFILE_CUSTOM)
        return user_show ? AIRY_VIS_SHOW : AIRY_VIS_HIDE;
    /* Self-test temperature readouts are a service feature: keep user choice. */
    if (element == OSD_GOGGLE_TEMP_TOP || element == OSD_GOGGLE_TEMP_LEFT ||
        element == OSD_GOGGLE_TEMP_RIGHT)
        return user_show ? AIRY_VIS_SHOW : AIRY_VIS_HIDE;
    return preset(profile, element);
}

bool airy_warning_element_visible(airy_profile_t profile, int element, bool user_show,
                                  bool osd_visible, bool warning_active, bool warning_critical) {
    if (element < 0 || element >= OSD_GOGGLE_NUM)
        return false;
    if (airy_profile_is_critical(element))
        return warning_active;
    const airy_vis_t vis = airy_profile_visibility(profile, element, user_show);
    if (element == OSD_GOGGLE_BATTERY_VOLTAGE) {
        const bool wanted = (vis == AIRY_VIS_SHOW) || warning_active;
        return wanted && (osd_visible || (warning_active && warning_critical));
    }
    return vis != AIRY_VIS_HIDE && osd_visible;
}
