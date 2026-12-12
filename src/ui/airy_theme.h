#pragma once

/* AIRY Theme: palette data (pure C, no LVGL) for the native Ripples menu.
 *
 * Themes recolour menu/UI roles only. They never touch the camera image,
 * the FC DisplayPort OSD glyphs, or warning colours (red/yellow warning
 * text, battery/overheat icons keep their own fixed colours). */

#include <stdbool.h>
#include <stdint.h>

#include "core/airy_settings.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AIRY_ROLE_ROOT_BG = 0, /* main-menu column, status bar, buttons      orig 0x131313 */
    AIRY_ROLE_PAGE_BG,     /* submenu / page background                  orig 0x202020 */
    AIRY_ROLE_TEXT,        /* normal text, slider bars                   orig per target */
    AIRY_ROLE_TEXT_DIS,    /* disabled text                              orig per target */
    AIRY_ROLE_SELECT,      /* selected-row highlight                     orig per target */
    AIRY_ROLE_BTN,         /* neutral control fill/border                orig 0x606060 */
    AIRY_ROLE_ACTIVE,      /* "editing" state (slider grab, dialog title) orig 0x00ff00 */
    AIRY_ROLE_ACCENT,      /* menu frame and focus borders               orig 0xff0000 */
    AIRY_ROLE_COUNT
} airy_theme_role_t;

typedef struct {
    const char *name;
    uint32_t c[AIRY_ROLE_COUNT];
} airy_palette_t;

const airy_palette_t *airy_theme_palette(airy_theme_t theme);
/* The original Ripples colours of this build target (what untouched code
 * still creates); used to remap existing objects in place. */
const airy_palette_t *airy_theme_original_palette(void);

/* Active theme: set once at boot from settings and on every user change. */
void airy_theme_set_current(airy_theme_t theme);
airy_theme_t airy_theme_current(void);
uint32_t airy_theme_hex(airy_theme_role_t role);

/* Map one colour that an object currently uses: if it equals a role colour
 * of either the original palette or the previously active theme, return the
 * same role's colour in the new theme (original red is never treated as
 * the accent, since it is the warning colour). Otherwise (warning reds, icons,
 * anything not owned by the theme) it is returned unchanged. */
uint32_t airy_theme_remap(uint32_t rgb, airy_theme_t from, airy_theme_t to);

const char *airy_theme_name(airy_theme_t theme);

/* Status bar colours. The status-bar icons are opaque images drawn for a
 * near-black bar, so the bar stays dark in every theme (light themes get a
 * dedicated dark bar instead of their light root colour). */
uint32_t airy_theme_bar_hex(airy_theme_t theme, bool fg);

#ifdef __cplusplus
}
#endif
