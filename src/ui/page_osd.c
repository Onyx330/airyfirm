#include "page_osd.h"
#include "ui/airy_diag_studio.h"

#include <stdio.h>

#include <log/log.h>
#include <minIni.h>

#include "../conf/ui.h"

#include "core/app_state.h"
#include "core/airy_diag_overlay.h"
#include "core/airy_profile.h"
#include "core/common.hh"
#include "core/osd.h"
#include "driver/hardware.h"
#include "lang/language.h"
#include "page_common.h"
#include "ui/ui_osd_element_pos.h"
#include "ui/ui_porting.h"
#include "ui/ui_style.h"
#include "util/math.h"

enum {
    ROW_OSD_ORBIT = 0,
    ROW_OSD_MODE,
    ROW_OSD_STARTUP_VISIBILITY,
    ROW_ADJUST_OSD_ELEMENTS,
    // AIRYFIRM rows, appended after the original settings.
    ROW_AIRY_VIEW,
    ROW_AIRY_PROFILE,
    ROW_AIRY_EDIT_CUSTOM,
    ROW_AIRY_DIAG,
    ROW_AIRY_DIAG_DETAIL,
    ROW_AIRY_DIAG_POS,
    ROW_AIRY_DIAG_PAGES,
    ROW_AIRY_CANOPY_RATIO,
    ROW_AIRY_CANOPY_LAYOUT,
    ROW_AIRY_CANOPY_BOOT,
    ROW_BACK,

    ROW_COUNT,
    ROW_USER_HINT = ROW_COUNT
};

static lv_coord_t col_dsc[] = {UI_OSD_COLS};
static lv_coord_t row_dsc[] = {UI_OSD_ROWS};
_Static_assert(ROW_COUNT <= MAX_PANELS, "page_osd has more rows than MAX_PANELS");
/* The note spans two rows after ROW_COUNT: the template must hold them, or
 * LVGL's grid reads past row_dsc (the V0.6 Record Option overflow class). */
_Static_assert(ROW_USER_HINT + 2 <= GRID_DSC_TRACKS(row_dsc), "OSD note outside the grid template");

static btn_group_t btn_group_osd_orbit;
static btn_group_t btn_group_osd_mode;
static btn_group_t btn_group_osd_startup_visibility;
static btn_group_t btn_group_airy_profile;
static btn_group_t btn_group_airy_diag;
static btn_group_t btn_group_airy_diag_detail;
static btn_group_t btn_group_airy_diag_pos;
static btn_group_t btn_group_airy_canopy_ratio;
static btn_group_t btn_group_airy_view;
static btn_group_t btn_group_airy_canopy_boot;
static lv_obj_t *osd_page;

static void page_osd_load_values(void) {
    // set ui values from settings
    btn_group_set_sel(&btn_group_osd_orbit, g_setting.osd.orbit);
    btn_group_set_sel(&btn_group_osd_mode, g_setting.osd.embedded_mode);
    btn_group_set_sel(&btn_group_osd_startup_visibility, g_setting.osd.startup_visibility);
    btn_group_set_sel(&btn_group_airy_view, g_setting.airy.canopy ? 1 : 0);
    btn_group_set_sel(&btn_group_airy_profile, g_setting.airy.profile);
    btn_group_set_sel(&btn_group_airy_diag, g_setting.airy.diag_enabled ? 1 : 0);
    btn_group_set_sel(&btn_group_airy_diag_detail, g_setting.airy.diag_level);
    btn_group_set_sel(&btn_group_airy_diag_pos, g_setting.airy.diag_pos);
    btn_group_set_sel(&btn_group_airy_canopy_ratio, g_setting.airy.canopy_43 ? 0 : 1);
    btn_group_set_sel(&btn_group_airy_canopy_boot, g_setting.airy.canopy_boot ? 1 : 0);
}

/* The page is taller than the screen. LVGL brings a selected row only just
 * inside, flush with the edge, where the goggle's optics hide it: keep the
 * neighbouring row in view too, the heading with the first row and the note
 * with the last. */
static void page_osd_show_row(int row) {
    lv_obj_update_layout(osd_page);
    lv_area_t view, r;
    lv_obj_get_coords(osd_page, &view);
    lv_obj_get_coords(pp_osd.p_arr.panel[row], &r);
    /* LVGL draws DISP_OVERSCAN more lines than the panel has (the orbit). */
    const lv_coord_t bottom = lv_disp_get_ver_res(NULL) - DISP_OVERSCAN - 1;
    if (view.y2 > bottom) view.y2 = bottom;
    const lv_coord_t margin = row_dsc[0] * 3 / 2;
    const lv_coord_t end = lv_obj_get_scroll_top(osd_page) + lv_obj_get_scroll_bottom(osd_page);
    lv_coord_t y = lv_obj_get_scroll_top(osd_page);
    if (row == 0) y = 0;
    else if (row == ROW_COUNT - 1) y = end;
    else if (r.y1 - margin < view.y1) y -= view.y1 + margin - r.y1;
    else if (r.y2 + margin > view.y2) y += r.y2 + margin - view.y2;
    lv_obj_scroll_to_y(osd_page, y < 0 ? 0 : y > end ? end : y, LV_ANIM_OFF);
}

/* The four corners, two lines of two: as they are on the picture, and in one
 * line their names do not fit. One row of the page, twice as high (page_osd_create). */
static void page_osd_create_corners(lv_obj_t *cont) {
    create_btn_group_item(&btn_group_airy_diag_pos, cont, 4, "Diag Position", "Top Left", "Top Right", "Bottom Left", "Bottom Right", ROW_AIRY_DIAG_POS);
    const lv_coord_t line = row_dsc[0] / 2;
    for (int i = 0; i < 4; i++) {
        btn_with_arr_t *b = &btn_group_airy_diag_pos.btn_a[i];
        lv_obj_set_grid_cell(b->container, LV_GRID_ALIGN_START, i % 2 ? 4 : 2, 1, LV_GRID_ALIGN_CENTER, ROW_AIRY_DIAG_POS, 1);
        lv_obj_set_style_translate_y(b->container, i < 2 ? -line : line, 0);
        // A name is wider than one option; the column after it is free.
        lv_obj_set_width(b->container, 2 * lv_obj_get_style_width(b->container, LV_PART_MAIN));
        lv_obj_set_width(b->btn, 2 * lv_obj_get_style_width(b->btn, LV_PART_MAIN));
    }
    lv_obj_set_style_translate_y(btn_group_airy_diag_pos.label, -line, 0);
}

static lv_obj_t *page_osd_create(lv_obj_t *parent, panel_arr_t *arr) {
    char buf[640];
    lv_obj_t *page = lv_menu_page_create(parent, NULL);
    osd_page = page;
    /* More rows than fit on the screen: the page scrolls (page_osd_show_row). */
    lv_obj_set_scroll_dir(page, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(page, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(page, UI_PAGE_VIEW_SIZE);
    lv_obj_add_style(page, &style_subpage, LV_PART_MAIN);

    lv_obj_t *section = lv_menu_section_create(page);
    lv_obj_add_style(section, &style_submenu, LV_PART_MAIN);
    lv_obj_set_size(section, UI_PAGE_VIEW_SIZE);

    create_text(NULL, section, false, "OSD:", LV_MENU_ITEM_BUILDER_VARIANT_2);

    lv_obj_t *cont = lv_obj_create(section);
    lv_obj_set_size(cont, UI_PAGE_VIEW_SIZE);
    lv_obj_set_pos(cont, 0, 0);
    /* As tall as all the rows, however many there are. A fixed height here left
     * the last row outside, and LVGL does not scroll at all to a row that the
     * content has no room for. */
    row_dsc[ROW_AIRY_DIAG_POS] = 2 * row_dsc[0]; // its options are on two lines
    lv_coord_t rows_h = 2 * row_dsc[0];
    for (int i = 0; i < GRID_DSC_TRACKS(row_dsc); i++) rows_h += row_dsc[i] + lv_obj_get_style_pad_row(cont, 0);
    lv_obj_set_height(cont, rows_h);
    lv_obj_set_height(section, LV_SIZE_CONTENT);
    lv_obj_set_layout(cont, LV_LAYOUT_GRID);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_style(cont, &style_context, LV_PART_MAIN);

    lv_obj_set_style_grid_column_dsc_array(cont, col_dsc, 0);
    lv_obj_set_style_grid_row_dsc_array(cont, row_dsc, 0);

    create_select_item(arr, cont);

    // create menu entries
    create_label_item(cont, _lang("Adjust OSD Elements"), 1, ROW_ADJUST_OSD_ELEMENTS, 1);
    snprintf(buf, sizeof(buf), "OSD %s", _lang("Orbit"));
    create_btn_group_item(&btn_group_osd_orbit, cont, 3, buf, _lang("Off"), _lang("Min"), _lang("Max"), "", ROW_OSD_ORBIT);
    snprintf(buf, sizeof(buf), "OSD %s", _lang("Mode"));
    create_btn_group_item(&btn_group_osd_mode, cont, 2, buf, "4x3", "16x9", "", "", ROW_OSD_MODE);
    create_btn_group_item(&btn_group_osd_startup_visibility, cont, 3, _lang("At Startup"), _lang("Show"), _lang("Hide"), _lang("Last"), "", ROW_OSD_STARTUP_VISIBILITY);
    // AIRYFIRM: goggle-native OSD profiles and live diagnostics.
    create_btn_group_item(&btn_group_airy_view, cont, 2, "OSD View", "Normal", "Full Canopy", "", "", ROW_AIRY_VIEW);
    // "Full Canopy" is wider than one option; the two columns after it are free.
    lv_obj_t *const wide[] = {btn_group_airy_view.btn_a[1].container, btn_group_airy_view.btn_a[1].btn};
    for (int i = 0; i < 2; i++)
        lv_obj_set_width(wide[i], 2 * lv_obj_get_style_width(wide[i], LV_PART_MAIN));
    create_btn_group_item(&btn_group_airy_profile, cont, 4, "AIRY Profiles", "Freestyle", "Race", "Clean", "Custom", ROW_AIRY_PROFILE);
    create_label_item(cont, "Edit Custom Profile", 1, ROW_AIRY_EDIT_CUSTOM, 2);
    create_btn_group_item(&btn_group_airy_diag, cont, 2, "Live Diagnostics", "Off", "On", "", "", ROW_AIRY_DIAG);
    create_btn_group_item(&btn_group_airy_diag_detail, cont, 3, "Diag Detail", "Compact", "Standard", "Advanced", "", ROW_AIRY_DIAG_DETAIL);
    page_osd_create_corners(cont);
    create_label_item(cont, "Diagnostics Pages", 1, ROW_AIRY_DIAG_PAGES, 2); // 2 columns: in one it scrolled sideways
    create_btn_group_item(&btn_group_airy_canopy_ratio,cont,2,"Canopy Ratio","4:3","16:9","","",ROW_AIRY_CANOPY_RATIO);
    create_label_item(cont,"Canopy widget editor",1,ROW_AIRY_CANOPY_LAYOUT,2);
    create_btn_group_item(&btn_group_airy_canopy_boot,cont,2,"Canopy Boot","OFF","ON","","",ROW_AIRY_CANOPY_BOOT);
    snprintf(buf, sizeof(buf), "< %s", _lang("Back"));
    create_label_item(cont, buf, 1, ROW_BACK, 1);

    lv_obj_t *label_user_hint = lv_label_create(cont);
    snprintf(buf, sizeof(buf), "%s\n%s.\n%s,\n%s.\n%s.",
             _lang("Note: The positioning preview will display all OSD elements. Some elements might"),
             _lang("not show during normal operation, depending on input source and conditions"),
             _lang("OSD Element positioning is based on a 1280x720 canvas"),
             _lang("Positions can be set for 4x3 and 16x9 modes separately"),
             _lang("the Show Element toggle is shared between both modes"));
    lv_label_set_text(label_user_hint, buf);
    lv_obj_set_style_text_font(label_user_hint, UI_PAGE_LABEL_FONT, 0);
    lv_obj_set_style_text_align(label_user_hint, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_text_color(label_user_hint, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
    lv_obj_set_style_pad_top(label_user_hint, UI_PAGE_TEXT_PAD, 0);
    lv_label_set_long_mode(label_user_hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_grid_cell(label_user_hint, LV_GRID_ALIGN_START, 1, 4,
                         LV_GRID_ALIGN_START, ROW_USER_HINT, 2);

    page_osd_load_values();

    // Set OSD orbit
    lvgl_screen_orbit(g_setting.osd.orbit > 0);

    return page;
}

// when changing settings in the element position preview,
// this is used to reflect the changes on this settings page,
// in case the changed setting is visible here
void page_osd_update_ui_elements() {
    btn_group_set_sel(&btn_group_osd_mode, g_setting.osd.embedded_mode);
}

static void open_element_pos_preview() {
    if (SOURCE_HDZERO == g_source_info.source) {
        progress_bar_begin(0);
        HDZero_open(hdzero_effective_bw());
        app_switch_to_hdzero(true);
    } else if (SOURCE_HDMI_IN == g_source_info.source) {
        app_switch_to_hdmi_in();
    } else {
        app_switch_to_analog(g_source_info.source == SOURCE_AV_IN);
    }

    ui_osd_element_pos_on_enter();
    app_state_push(APP_STATE_OSD_ELEMENT_PREV);
}

// AIRYFIRM V0.6.1 (AF-09): Custom becomes the active profile only when the
// edited layout is saved; Cancel leaves the previous profile untouched.
static void airy_custom_profile_saved(void) {
    airy_settings_put_profile(&g_setting.airy, AIRY_PROFILE_CUSTOM, SETTING_INI);
    btn_group_set_sel(&btn_group_airy_profile, AIRY_PROFILE_CUSTOM);
    LOGI("AIRY profile: %s (custom layout saved)", airy_profile_name(g_setting.airy.profile));
}

static void on_click(uint8_t key, int sel) {
    switch (sel) {

    case ROW_ADJUST_OSD_ELEMENTS:
        open_element_pos_preview();
        break;

    case ROW_AIRY_VIEW:
        btn_group_toggle_sel(&btn_group_airy_view);
        if (airy_settings_put_canopy(&g_setting.airy, btn_group_get_sel(&btn_group_airy_view) == 1, SETTING_INI)) {
            // Whoever chooses an OSD wants to see it: also when it had been
            // switched off by the button in flight.
            if (!g_setting.osd.is_visible) {
                g_setting.osd.is_visible = true;
                settings_put_bool("osd", "is_visible", true);
            }
            airy_diag_overlay_invalidate();
        }
        btn_group_set_sel(&btn_group_airy_view, g_setting.airy.canopy ? 1 : 0);
        LOGI("AIRY OSD view: %s", g_setting.airy.canopy ? "Full Canopy" : "Normal");
        break;
    case ROW_AIRY_CANOPY_RATIO: /* the wings only: OSD Mode and the picture stay as they are */
        btn_group_toggle_sel(&btn_group_airy_canopy_ratio);
        if(ini_putl(AIRY_INI_SECTION,"canopy_43",btn_group_get_sel(&btn_group_airy_canopy_ratio)==0,SETTING_INI)) {
            g_setting.airy.canopy_43=btn_group_get_sel(&btn_group_airy_canopy_ratio)==0;
            airy_diag_overlay_invalidate();
        }
        break;
    case ROW_AIRY_CANOPY_LAYOUT:
        app_exit_menu();
        app_state_push(APP_STATE_VIDEO);
        airy_studio_open_canopy();
        break;
    case ROW_AIRY_CANOPY_BOOT:
        if(ini_putl(AIRY_INI_SECTION,"canopy_boot",!g_setting.airy.canopy_boot,SETTING_INI)) {
            g_setting.airy.canopy_boot=!g_setting.airy.canopy_boot;
            btn_group_set_sel(&btn_group_airy_canopy_boot,g_setting.airy.canopy_boot?1:0);
        }
        break;
    case ROW_AIRY_PROFILE:
        btn_group_toggle_sel(&btn_group_airy_profile);
        airy_settings_put_profile(&g_setting.airy, btn_group_get_sel(&btn_group_airy_profile), SETTING_INI);
        page_osd_load_values();
        LOGI("AIRY profile: %s", airy_profile_name(g_setting.airy.profile));
        break;

    case ROW_AIRY_EDIT_CUSTOM:
        // Custom is the original per-element layout; edit it with the
        // original Ripples element editor (show/hide, 4:3 and 16:9
        // positions, save, cancel, reset all). The editor previews every
        // element whatever the active profile.
        open_element_pos_preview();
        ui_osd_element_pos_set_save_hook(airy_custom_profile_saved);
        break;

    case ROW_AIRY_DIAG:
        btn_group_toggle_sel(&btn_group_airy_diag);
        airy_settings_put_diag_enabled(&g_setting.airy, btn_group_get_sel(&btn_group_airy_diag) == 1, SETTING_INI);
        airy_diag_overlay_invalidate();
        break;

    case ROW_AIRY_DIAG_PAGES:
        app_exit_menu();
        app_state_push(APP_STATE_VIDEO);
        airy_studio_open();
        break;

    case ROW_AIRY_DIAG_DETAIL:
        btn_group_toggle_sel(&btn_group_airy_diag_detail);
        airy_settings_put_diag_level(&g_setting.airy, btn_group_get_sel(&btn_group_airy_diag_detail), SETTING_INI);
        airy_diag_overlay_invalidate();
        break;

    case ROW_AIRY_DIAG_POS:
        btn_group_toggle_sel(&btn_group_airy_diag_pos);
        airy_settings_put_diag_pos(&g_setting.airy, btn_group_get_sel(&btn_group_airy_diag_pos), SETTING_INI);
        airy_diag_overlay_invalidate();
        break;

    case ROW_OSD_STARTUP_VISIBILITY:
        btn_group_toggle_sel(&btn_group_osd_startup_visibility);
        g_setting.osd.startup_visibility = btn_group_get_sel(&btn_group_osd_startup_visibility);
        ini_putl("osd", "startup_visibility", g_setting.osd.startup_visibility, SETTING_INI);
        break;

    case ROW_OSD_MODE:
        btn_group_toggle_sel(&btn_group_osd_mode);
        g_setting.osd.embedded_mode = btn_group_get_sel(&btn_group_osd_mode);
        ini_putl("osd", "embedded_mode", g_setting.osd.embedded_mode, SETTING_INI);
        osd_update_element_positions();
        break;

    case ROW_OSD_ORBIT:
        btn_group_toggle_sel(&btn_group_osd_orbit);
        g_setting.osd.orbit = btn_group_get_sel(&btn_group_osd_orbit);
        ini_putl("osd", "orbit", g_setting.osd.orbit, SETTING_INI);
        lvgl_screen_orbit(g_setting.osd.orbit > 0);
        break;

    default:
        break;
    }
}

static void on_enter(void) {
    page_osd_load_values(); // the element editor and the Canopy change some of them elsewhere
    page_osd_show_row(0);
}

static void on_roller(uint8_t key) {
    page_osd_show_row(pp_osd.p_arr.cur);
}

page_pack_t pp_osd = {
    .p_arr = {
        .cur = 0,
        .max = ROW_COUNT},
    .name = "OSD",
    .create = page_osd_create,
    .enter = on_enter,
    .exit = NULL,
    .on_created = NULL,
    .on_update = NULL,
    .on_roller = on_roller,
    .on_click = on_click,
    .on_right_button = NULL,
};
