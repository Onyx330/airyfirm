#include "core/airy_settings.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>

#include <minIni.h>

const airy_setting_t g_airy_setting_defaults = {
    .profile = AIRY_PROFILE_CUSTOM,
    .canopy = false,
    .canopy_boot = true,
    .canopy_43 = true,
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

bool airy_parse_long_strict(const char *text, long *out) {
    if (!text || !out)
        return false;
    while (isspace((unsigned char)*text))
        text++;
    if (*text == '\0')
        return false;
    errno = 0;
    char *end = NULL;
    long v = strtol(text, &end, 10);
    if (end == text || errno == ERANGE)
        return false;
    while (isspace((unsigned char)*end))
        end++;
    if (*end != '\0')
        return false; /* trailing junk: "2abc", "0x3", "1.5" */
    *out = v;
    return true;
}

/* AIRYFIRM V0.6.1 (AF-07): minIni's ini_getl() is strtol() without an end
 * check, so "abc" read as 0 (Freestyle) and "2abc" as 2 (Clean): a damaged
 * file silently selected another preset. Only a whole decimal number is a
 * value; anything else is "missing" and the caller's default applies. */
static long get_strict(const char *key, long def, const char *ini_file) {
    char buf[32];
    if (ini_gets(AIRY_INI_SECTION, key, "", buf, sizeof(buf), ini_file) <= 0)
        return def;
    long v;
    return airy_parse_long_strict(buf, &v) ? v : def;
}

void airy_settings_load(airy_setting_t *s, const char *ini_file) {
    if (!s)
        return;
    *s = g_airy_setting_defaults;
    if (!ini_file)
        return;
    s->profile = airy_profile_from_long(get_strict("profile", g_airy_setting_defaults.profile, ini_file));
    s->theme = airy_theme_from_long(get_strict("theme", g_airy_setting_defaults.theme, ini_file));
    long diag = get_strict("diag", 0, ini_file);
    s->diag_enabled = (diag == 1); /* anything but an explicit 1 keeps it Off */
    s->diag_level = airy_diag_level_from_long(get_strict("diag_level", g_airy_setting_defaults.diag_level, ini_file));
    s->diag_pos = airy_diag_pos_from_long(get_strict("diag_pos", g_airy_setting_defaults.diag_pos, ini_file));
    const long view = get_strict("osd_view", -1, ini_file);
    if (view == 0 || view == 1)
        s->canopy = view == 1;
    else /* AIRY_PROFILE_CANOPY was 4 */
        s->canopy = get_strict("profile", -1, ini_file) == 4 && get_strict("canopy_hud", 1, ini_file) == 1 &&
                    get_strict("canopy_hybrid", 1, ini_file) == 0;
    s->canopy_boot = get_strict("canopy_boot", 1, ini_file) == 1;
    s->canopy_43 = get_strict("canopy_43", 1, ini_file) != 0;
    s->diag_v3 = get_strict("diag_v3", 0, ini_file) == 1;
}

static int put(const char *key, long v, const char *ini_file) {
    if (!ini_file)
        return 0;
    return ini_putl(AIRY_INI_SECTION, key, v, ini_file);
}

int airy_settings_put_canopy(airy_setting_t *s, bool full, const char *ini_file) {
    if (!put("osd_view", full ? 1 : 0, ini_file)) return 0;
    s->canopy = full;
    return 1;
}

int airy_settings_put_profile(airy_setting_t *s, airy_profile_t v, const char *ini_file) {
    s->profile = airy_profile_from_long(v);
    /* Over an old file's "4" the view has to be written down with it. */
    return put("osd_view", s->canopy ? 1 : 0, ini_file) && put("profile", s->profile, ini_file);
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
