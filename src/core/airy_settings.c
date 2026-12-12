#include "core/airy_settings.h"

#include <minIni.h>

const airy_setting_t g_airy_setting_defaults = {
    .profile = AIRY_PROFILE_CUSTOM,
    .theme = AIRY_DEFAULT_THEME,
    .diag_enabled = false,
    .diag_level = AIRY_DIAG_COMPACT,
    .diag_pos = AIRY_DIAG_POS_TOP_RIGHT,
};

airy_profile_t airy_profile_from_long(long v) {
    return (v >= 0 && v < AIRY_PROFILE_COUNT) ? (airy_profile_t)v : g_airy_setting_defaults.profile;
}

airy_theme_t airy_theme_from_long(long v) {
    return (v >= 0 && v < AIRY_THEME_COUNT) ? (airy_theme_t)v : g_airy_setting_defaults.theme;
}

airy_diag_level_t airy_diag_level_from_long(long v) {
    return (v >= 0 && v < AIRY_DIAG_LEVEL_COUNT) ? (airy_diag_level_t)v : g_airy_setting_defaults.diag_level;
}

airy_diag_pos_t airy_diag_pos_from_long(long v) {
    return (v >= 0 && v < AIRY_DIAG_POS_COUNT) ? (airy_diag_pos_t)v : g_airy_setting_defaults.diag_pos;
}

void airy_settings_load(airy_setting_t *s, const char *ini_file) {
    if (!s)
        return;
    *s = g_airy_setting_defaults;
    if (!ini_file)
        return;
    s->profile = airy_profile_from_long(ini_getl(AIRY_INI_SECTION, "profile", g_airy_setting_defaults.profile, ini_file));
    s->theme = airy_theme_from_long(ini_getl(AIRY_INI_SECTION, "theme", g_airy_setting_defaults.theme, ini_file));
    long diag = ini_getl(AIRY_INI_SECTION, "diag", 0, ini_file);
    s->diag_enabled = (diag == 1); /* anything but an explicit 1 keeps it Off */
    s->diag_level = airy_diag_level_from_long(ini_getl(AIRY_INI_SECTION, "diag_level", g_airy_setting_defaults.diag_level, ini_file));
    s->diag_pos = airy_diag_pos_from_long(ini_getl(AIRY_INI_SECTION, "diag_pos", g_airy_setting_defaults.diag_pos, ini_file));
}

static int put(const char *key, long v, const char *ini_file) {
    if (!ini_file)
        return 0;
    return ini_putl(AIRY_INI_SECTION, key, v, ini_file);
}

int airy_settings_put_profile(airy_setting_t *s, airy_profile_t v, const char *ini_file) {
    s->profile = airy_profile_from_long(v);
    return put("profile", s->profile, ini_file);
}

int airy_settings_put_theme(airy_setting_t *s, airy_theme_t v, const char *ini_file) {
    s->theme = airy_theme_from_long(v);
    return put("theme", s->theme, ini_file);
}

int airy_settings_put_diag_enabled(airy_setting_t *s, bool v, const char *ini_file) {
    s->diag_enabled = v;
    return put("diag", v ? 1 : 0, ini_file);
}

int airy_settings_put_diag_level(airy_setting_t *s, airy_diag_level_t v, const char *ini_file) {
    s->diag_level = airy_diag_level_from_long(v);
    return put("diag_level", s->diag_level, ini_file);
}

int airy_settings_put_diag_pos(airy_setting_t *s, airy_diag_pos_t v, const char *ini_file) {
    s->diag_pos = airy_diag_pos_from_long(v);
    return put("diag_pos", s->diag_pos, ini_file);
}
