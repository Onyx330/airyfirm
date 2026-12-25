#pragma once

/* AIRYFIRM UI extension settings (OSD profiles, themes, live diagnostics).
 * Stored in their own [airy] section of setting.ini so original Ripples keys
 * are never rewritten. Pure C: no LVGL, testable on the host. */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AIRY_INI_SECTION "airy"

typedef enum {
    AIRY_PROFILE_FREESTYLE = 0,
    AIRY_PROFILE_RACE,
    AIRY_PROFILE_CLEAN,
    AIRY_PROFILE_CUSTOM, /* the original Ripples per-element OSD settings */
    AIRY_PROFILE_COUNT
} airy_profile_t;

typedef enum {
    AIRY_THEME_PURPLE = 0,
    AIRY_THEME_BLUE,
    AIRY_THEME_BLACK,
    AIRY_THEME_WHITE,
    AIRY_THEME_RED,
    AIRY_THEME_GRAY,
    AIRY_THEME_COUNT
} airy_theme_t;

typedef enum {
    AIRY_DIAG_COMPACT = 0,
    AIRY_DIAG_STANDARD,
    AIRY_DIAG_ADVANCED,
    AIRY_DIAG_LEVEL_COUNT
} airy_diag_level_t;

typedef enum {
    AIRY_DIAG_POS_TOP_LEFT = 0,
    AIRY_DIAG_POS_TOP_RIGHT,
    AIRY_DIAG_POS_BOTTOM_LEFT,
    AIRY_DIAG_POS_BOTTOM_RIGHT,
    AIRY_DIAG_POS_COUNT
} airy_diag_pos_t;

typedef struct {
    airy_profile_t profile;
    airy_theme_t theme;
    bool diag_enabled;
    airy_diag_level_t diag_level;
    airy_diag_pos_t diag_pos;
    /* OSD View: false Normal (the goggle's own OSD as the profile says, and all
     * of Betaflight's), true Full Canopy. Apart from the profile on purpose:
     * coming back from the Canopy is never another OSD than before. */
    bool canopy;
    bool canopy_boot;
    bool canopy_43;     /* wings on a centred 4:3 area (default) or on 16:9; the HUD only */
} airy_setting_t;

#define AIRY_DEFAULT_THEME AIRY_THEME_PURPLE

extern const airy_setting_t g_airy_setting_defaults;

/* Range-checked conversions: any out-of-range stored value yields the
 * default for that single key; other keys are unaffected. */
airy_profile_t airy_profile_from_long(long v);
airy_theme_t airy_theme_from_long(long v);
airy_diag_level_t airy_diag_level_from_long(long v);
/* Whole-string decimal parse (surrounding spaces allowed). False for empty
 * text, trailing characters, hexadecimal or out-of-range numbers. */
bool airy_parse_long_strict(const char *text, long *out);
airy_diag_pos_t airy_diag_pos_from_long(long v);

/* Files of older versions: the Canopy was profile 4, with canopy_hud and
 * canopy_hybrid (default 1) beside it. Full becomes Full Canopy; Hybrid, or the
 * HUD off, becomes Normal; the profile before it was not kept, so it is Custom
 * (every element's own Show setting). The old keys stay in the file; "osd_view"
 * decides once it is there.
 *
 * Diagnostics had a free layout of widgets (diag_v3 = 1 and [airy_v3]
 * layout_<level>_<4:3>). Now it has one of four corners: diag_pos, which older
 * files have as well. Where only the layout was ever chosen, the corner its
 * widgets were in is taken. Those old keys stay in the file too.
 *
 * Load from / save to an ini file. A file without an [airy] section (an
 * original Ripples setting.ini) loads as the defaults, which keep the
 * original OSD behaviour (Custom profile = the existing element settings). */
void airy_settings_load(airy_setting_t *s, const char *ini_file);
int airy_settings_put_profile(airy_setting_t *s, airy_profile_t v, const char *ini_file);
int airy_settings_put_canopy(airy_setting_t *s, bool full, const char *ini_file);
int airy_settings_put_theme(airy_setting_t *s, airy_theme_t v, const char *ini_file);
int airy_settings_put_diag_enabled(airy_setting_t *s, bool v, const char *ini_file);
int airy_settings_put_diag_level(airy_setting_t *s, airy_diag_level_t v, const char *ini_file);
int airy_settings_put_diag_pos(airy_setting_t *s, airy_diag_pos_t v, const char *ini_file);

#ifdef __cplusplus
}
#endif
