#include "ui/airy_theme_apply.h"

#include <lvgl/lvgl.h>

#include "core/osd.h"
#include "ui/airy_theme.h"
#include "ui/ui_statusbar.h"
#include "ui/ui_style.h"

static lv_color_t col(airy_theme_role_t role) {
    return lv_color_hex(airy_theme_hex(role));
}

void airy_theme_apply_styles(void) {
    lv_style_set_bg_color(&style_rootmenu, col(AIRY_ROLE_ROOT_BG));
    lv_style_set_text_color(&style_rootmenu, col(AIRY_ROLE_TEXT));
    lv_style_set_border_color(&style_rootmenu, col(AIRY_ROLE_ACCENT));

    lv_style_set_bg_color(&style_submenu, col(AIRY_ROLE_PAGE_BG));
    lv_style_set_text_color(&style_submenu, col(AIRY_ROLE_TEXT));

    lv_style_set_border_color(&style_pb, col(AIRY_ROLE_ACCENT));
    lv_style_set_border_color(&style_pb_dark, col(AIRY_ROLE_PAGE_BG));

    lv_style_set_bg_color(&style_context, col(AIRY_ROLE_PAGE_BG));
    lv_style_set_text_color(&style_context, col(AIRY_ROLE_TEXT));

    lv_style_set_bg_color(&style_statusbar, col(AIRY_ROLE_ROOT_BG));

    lv_style_set_bg_color(&style_silder_main, col(AIRY_ROLE_TEXT));
    lv_style_set_bg_color(&style_silder_select, col(AIRY_ROLE_ACTIVE));
    lv_style_set_bg_color(&style_silder_indicator, col(AIRY_ROLE_TEXT));
    lv_style_set_bg_color(&style_silder_knob, col(AIRY_ROLE_TEXT));

    lv_style_set_bg_color(&style_select, col(AIRY_ROLE_SELECT));

    lv_style_set_bg_color(&style_dropdown, col(AIRY_ROLE_BTN));
    lv_style_set_text_color(&style_dropdown, col(AIRY_ROLE_TEXT));
    lv_style_set_border_color(&style_dropdown, col(AIRY_ROLE_ACCENT));

    lv_style_set_bg_color(&style_keyboard[KB_STYLE_MAIN], col(AIRY_ROLE_BTN));
    lv_style_set_text_color(&style_keyboard[KB_STYLE_MAIN], col(AIRY_ROLE_TEXT));
    lv_style_set_border_color(&style_keyboard[KB_STYLE_MAIN], col(AIRY_ROLE_ACCENT));
    lv_style_set_bg_color(&style_keyboard[KB_STYLE_KEY], col(AIRY_ROLE_PAGE_BG));
    lv_style_set_text_color(&style_keyboard[KB_STYLE_KEY], col(AIRY_ROLE_TEXT));
    lv_style_set_border_color(&style_keyboard[KB_STYLE_KEY], col(AIRY_ROLE_ACCENT));
    lv_style_set_bg_color(&style_keyboard[KB_STYLE_TEXT], col(AIRY_ROLE_PAGE_BG));
    lv_style_set_text_color(&style_keyboard[KB_STYLE_TEXT], col(AIRY_ROLE_TEXT));
    lv_style_set_border_color(&style_keyboard[KB_STYLE_TEXT], col(AIRY_ROLE_ACCENT));
    lv_style_set_border_color(&style_keyboard[KB_STYLE_CURSOR], col(AIRY_ROLE_TEXT));
    /* style_scan (red scan marker) and style_osd (OSD layer) are left alone. */
}

static const lv_style_prop_t remap_props[] = {
    LV_STYLE_TEXT_COLOR, LV_STYLE_BG_COLOR, LV_STYLE_BORDER_COLOR, LV_STYLE_IMG_RECOLOR,
};

static int remap_obj(lv_obj_t *obj, airy_theme_t from, airy_theme_t to) {
    int changed = 0;
    for (uint32_t i = 0; i < obj->style_cnt; i++) {
        _lv_obj_style_t *os = &obj->styles[i];
        if (!os->is_local || os->is_trans)
            continue;
        bool any = false;
        for (unsigned p = 0; p < sizeof(remap_props) / sizeof(remap_props[0]); p++) {
            lv_style_value_t v;
            if (lv_style_get_prop(os->style, remap_props[p], &v) != LV_STYLE_RES_FOUND)
                continue;
            uint32_t rgb = lv_color_to32(v.color) & 0xffffff;
            uint32_t mapped = airy_theme_remap(rgb, from, to);
            if (mapped != rgb) {
                v.color = lv_color_hex(mapped);
                lv_style_set_prop(os->style, remap_props[p], v);
                any = true;
                changed++;
            }
        }
        if (any)
            lv_obj_refresh_style(obj, os->selector, LV_STYLE_PROP_ANY);
    }
    return changed;
}

static int walk(lv_obj_t *obj, airy_theme_t from, airy_theme_t to) {
    if (osd_is_layer(obj) || lv_obj_check_type(obj, &lv_canvas_class) || statusbar_is_container(obj))
        return 0; /* goggle OSD, canvas overlays and the status bar are handled elsewhere */
    int changed = remap_obj(obj, from, to);
    uint32_t n = lv_obj_get_child_cnt(obj);
    for (uint32_t i = 0; i < n; i++)
        changed += walk(lv_obj_get_child(obj, i), from, to);
    return changed;
}

int airy_theme_apply(airy_theme_t theme) {
    airy_theme_t from = airy_theme_current();
    uint32_t old_bar_fg = airy_theme_bar_hex(from, true);
    airy_theme_set_current(theme);
    airy_theme_t to = airy_theme_current();

    airy_theme_apply_styles();
    lv_obj_report_style_change(NULL); /* refresh every user of the shared styles */

    statusbar_apply_theme(old_bar_fg);
    int changed = walk(lv_scr_act(), from, to);
    changed += walk(lv_layer_top(), from, to);
    lv_obj_invalidate(lv_scr_act());
    return changed;
}
