#pragma once

#include "core/airy_settings.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Write the current theme's colours into the shared Ripples styles
 * (style_rootmenu, style_submenu, ...). Called by style_init(). The styles
 * are static objects: nothing is allocated. */
void airy_theme_apply_styles(void);

/* Switch theme at runtime: update shared styles in place, then walk the
 * existing UI objects once and remap their local theme colours. No LVGL
 * object is created or deleted; the OSD layers and canvases are skipped.
 * Returns the number of local colour properties changed. */
int airy_theme_apply(airy_theme_t theme);

#ifdef __cplusplus
}
#endif
