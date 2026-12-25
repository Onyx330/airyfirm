#include "osd.h"

#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include <log/log.h>
#include <lvgl/lvgl.h>
#include <minIni.h>

#include "core/airy_diag_overlay.h"
#include "core/airy_fc_mask.h"
#include "core/airy_metrics.h"
#include "core/airy_profile.h"
#include "core/app_state.h"
#include "core/battery.h"
#include "core/common.hh"
#include "core/dvr.h"
#include "core/elrs.h"
#include "core/msp_displayport.h"
#include "core/scan_core.h"
#include "core/settings.h"
#include "platform/paths.h"

#include "driver/dm5680.h"
#include "driver/fans.h"
#include "driver/hardware.h"
#include "driver/i2c.h"
#include "driver/nct75.h"
#include "driver/rtc.h"
#include "driver/rtc6715.h"
#include "ui/airy_canopy_view.h"
#include "ui/page_common.h"
#include "ui/page_fans.h"
#include "ui/page_scannow.h"
#include "ui/ui_image_setting.h"
#include "ui/ui_porting.h"

// AIRYFIRM profiles: effective visibility of a goggle-native OSD element.
// Custom returns the stored per-element Show setting unchanged.
static inline airy_vis_t osd_elem_vis(int element) {
    // Full Canopy on screen: only the warnings of the goggle's own OSD stay. The
    // moment it is not (airy_canopy_on), all of the pilot's elements are back.
    if (airy_canopy_on() && !airy_profile_is_critical(element))
        return AIRY_VIS_HIDE;
    return airy_profile_visibility(g_setting.airy.profile, element,
                                   g_setting.osd.element[element].show);
}
static inline bool osd_elem_shown(int element) {
    return osd_elem_vis(element) != AIRY_VIS_HIDE;
}
// AIRYFIRM V0.6.1: power/thermal warnings override every display preference.
static inline bool osd_warning_shown(int element, bool osd_visible, bool active, bool critical) {
    if (airy_canopy_on() && !airy_profile_is_critical(element)) // as a profile that hides it: an active warning still shows it
        return active && (osd_visible || critical);
    return airy_warning_element_visible(g_setting.airy.profile, element,
                                        g_setting.osd.element[element].show,
                                        osd_visible, active, critical);
}

extern const lv_font_t conthrax_26;
extern const lv_font_t robotomono_26;

typedef enum {
    FC_VARIANT_UNKNOWN = 0,
    FC_VARIANT_ARDU,
    FC_VARIANT_BTFL,
    FC_VARIANT_EMUF,
    FC_VARIANT_INAV,
    FC_VARIANT_QUIC
} fc_variant_t;

//////////////////////////////////////////////////////////////////
// local
static sem_t osd_semaphore;
static osd_resource_t is_fhd;
static fc_variant_t g_fc_variant_type = FC_VARIANT_UNKNOWN;

static uint16_t osd_buf_shadow[HD_VMAX][HD_HMAX];
static char clock_date[32] = {"2023/08/10"},
            clock_time[32] = {"12:00:00"},
            clock_format[8] = {"PM"};
static int clock_format_offsets[OSD_RESOURCE_TOTAL];

extern lv_style_t style_osd;
extern pthread_mutex_t lvgl_mutex;
extern int gif_cnt;

// The two GIF elements (low battery, VRX overheat) used to have their source
// re-set on every OSD refresh, which tore the decoder down and re-read the file
// from flash thousands of times an hour whether or not the element was even
// visible. That is wasteful, and it is also how the app died: a single failed
// open leaves lv_gif holding a NULL decoder that its 10 ms timer dereferences.
// The path is constant in practice, so only touch the source when it changes -
// which still picks up a resource swapped in on the SD card, at no per-tick
// cost. Indexed by is_fhd, matching the widget arrays.
static char osd_gif_src_battery_low[2][128];
static char osd_gif_src_vrx_temp[2][128];

static void osd_gif_set_src_cached(lv_obj_t *obj, char *cache, size_t cache_len, const char *path) {
    if (!obj || strcmp(cache, path) == 0)
        return;
    lv_gif_set_src(obj, path);
    snprintf(cache, cache_len, "%s", path);
}

// Use SDCARD for Embedded Glyph if the glyph exists otherwise use goggle FS
void osd_resource_path(char *buf, const char *fmt, osd_resource_t osd_resource_type, ...) {
    char filename[128];
    char buf2[128];

    va_list args;
    va_start(args, osd_resource_type);
    vsnprintf(filename, sizeof(filename), fmt, args);
    va_end(args);
    strcpy(buf2, buf);
    strcpy(buf, path_extsd());
    strcat(buf, "/resource/OSD/GOGGLE/");

    if (osd_resource_type == OSD_RESOURCE_1080) {
        strcat(buf, "FHD/");
    }
    strcat(buf, filename);

    if (access(buf, F_OK) != 0) {
        strcpy(buf, buf2);
        strcpy(buf, path_app());
        strcat(buf, "/resource/OSD/GOGGLE/");
        if (osd_resource_type == OSD_RESOURCE_1080) {
            strcat(buf, "FHD/");
        }
        strcat(buf, filename);
    }

    memmove(buf + 2, buf, strlen(buf) + 2);
    buf[0] = 'A';
    buf[1] = ':';
}

void osd_toggle() {
    g_setting.osd.is_visible = !g_setting.osd.is_visible;
    if (g_setting.osd.is_visible) {
        channel_osd_mode = CHANNEL_SHOWTIME;
    }

    settings_put_bool("osd", "is_visible", g_setting.osd.is_visible);
}

#if defined(HDZGOGGLE) || defined(HDZGOGGLE2)

// Show/hide the FPGA-drawn recording square (reg 0x8d bit0). Unlike the LVGL
// OSD this is a primitive rendered inside the FPGA, so it needs no OSD plane
// lock and works on HDMI In at every frame rate.
void osd_show_hdmi_in_dvr(uint8_t is_show) {
    uint8_t reg;

    reg = I2C_Read(ADDR_FPGA, 0x8d);
    // Keyed off is_show, not dvr_is_recording: the caller decides. Reading the
    // global here made osd_show_hdmi_in_dvr(0) a no-op whenever recording was
    // still active, so the "clear it on the way out" call could leave the
    // square lit.
    if (is_show)
        reg |= 0x01;
    else
        reg &= 0xfe;
    I2C_Write(ADDR_FPGA, 0x8d, reg);
}

void osd_hdmi_in_dvr_update() {
    static uint8_t last_dvr_is_recording = 0;

    if (g_source_info.source != SOURCE_HDMI_IN) {
        if (last_dvr_is_recording != 0) {
            osd_show_hdmi_in_dvr(0);
            last_dvr_is_recording = 0;
        }
        return;
    }

    if (last_dvr_is_recording == dvr_is_recording)
        return;

    osd_show_hdmi_in_dvr(dvr_is_recording);

    last_dvr_is_recording = dvr_is_recording;
}
#endif
///////////////////////////////////////////////////////////////////////////////
// these are local for OSD controlling
static osd_hdzero_t g_osd_hdzero;
static lv_obj_t *img_arr[2][HD_VMAX][HD_HMAX];
static lv_obj_t *scr_main;
static lv_obj_t *scr_osd[2];                                                    // 0=720p,1=1080p
static uint32_t osdFont_hd[OSD_VNUM][OSD_HNUM][OSD_HEIGHT_HD][OSD_WIDTH_HD];    // 0x00bbggrr
static uint32_t osdFont_fhd[OSD_VNUM][OSD_HNUM][OSD_HEIGHT_FHD][OSD_WIDTH_FHD]; // 0x00bbggrr
static osd_font_t osd_font_hd;
static osd_font_t osd_font_fhd;
static lv_obj_t *analog_rssi_bar;
#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
bool osd_element_preview_analog = false;
#endif

void osd_llock_show(bool bShow) {
    char buf[128];

    if (!bShow || !osd_elem_shown(OSD_GOGGLE_LATENCY_LOCK)) {
        lv_obj_add_flag(g_osd_hdzero.latency_lock[is_fhd], LV_OBJ_FLAG_HIDDEN);
        return;
    }

    if (g_latency_locked) {
        osd_resource_path(buf, "%s", is_fhd, LLOCK_bmp);
        lv_img_set_src(g_osd_hdzero.latency_lock[is_fhd], buf);
        lv_obj_clear_flag(g_osd_hdzero.latency_lock[is_fhd], LV_OBJ_FLAG_HIDDEN);
    } else
        lv_obj_add_flag(g_osd_hdzero.latency_lock[is_fhd], LV_OBJ_FLAG_HIDDEN);
}

void osd_rec_show(bool bShow) {
    char buf[128];

    // The Canopy shows REC on its left wing. Without that wing on screen (on its
    // way, or a message under it) recording had no sign at all.
    const bool rec_unseen = airy_canopy_on() && dvr_is_recording && !airy_canopy_view_settled(is_fhd, true);

    if (!bShow || !(osd_elem_shown(OSD_GOGGLE_SD_REC) || rec_unseen)) {
        lv_obj_add_flag(g_osd_hdzero.sd_rec[is_fhd], LV_OBJ_FLAG_HIDDEN);
        return;
    }

    if (!g_sdcard_enable || !g_sdcard_ready) {
        osd_resource_path(buf, "%s", is_fhd, noSdcard_bmp);
        lv_img_set_src(g_osd_hdzero.sd_rec[is_fhd], buf);
        lv_obj_clear_flag(g_osd_hdzero.sd_rec[is_fhd], LV_OBJ_FLAG_HIDDEN);
    } else {
        if (dvr_is_recording) {
            osd_resource_path(buf, "%s", is_fhd, recording_bmp);
            lv_img_set_src(g_osd_hdzero.sd_rec[is_fhd], buf);
            lv_obj_clear_flag(g_osd_hdzero.sd_rec[is_fhd], LV_OBJ_FLAG_HIDDEN);
        } else
            lv_obj_add_flag(g_osd_hdzero.sd_rec[is_fhd], LV_OBJ_FLAG_HIDDEN);
    }
#if defined(HDZGOGGLE) || defined(HDZGOGGLE2)
    osd_hdmi_in_dvr_update();
#endif
}

void osd_battery_low_show() {
    char buf[128];
    if (g_setting.power.warning_type == SETTING_POWER_WARNING_TYPE_BEEP) { // Beep only
        lv_obj_add_flag(g_osd_hdzero.battery_low[is_fhd], LV_OBJ_FLAG_HIDDEN);
        return;
    }

    bool show_gif;
    bool blink = false;
    if (g_setting.power.warning_type == SETTING_POWER_WARNING_TYPE_GRADUAL) {
        battery_warn_level_t lvl = battery_warn_level();
        show_gif = lvl >= BATTERY_WARN_SLOW;
        // blink at the rapid/critical stages to mirror the menu battery icon (400 ms phase)
        blink = (lvl >= BATTERY_WARN_RAPID) && ((lv_tick_get() / 400) % 2);
    } else
        show_gif = battery_is_low();

    if (!blink && osd_warning_shown(OSD_GOGGLE_BATTERY_LOW, true, show_gif, show_gif)) {
        osd_resource_path(buf, "%s", is_fhd, lowBattery_gif);
        osd_gif_set_src_cached(g_osd_hdzero.battery_low[is_fhd], osd_gif_src_battery_low[is_fhd],
                               sizeof(osd_gif_src_battery_low[is_fhd]), buf);
        lv_obj_clear_flag(g_osd_hdzero.battery_low[is_fhd], LV_OBJ_FLAG_HIDDEN);
    } else
        lv_obj_add_flag(g_osd_hdzero.battery_low[is_fhd], LV_OBJ_FLAG_HIDDEN);
}

void osd_battery_voltage_show(bool bShow) {
    const bool is_gradual = (g_setting.power.warning_type == SETTING_POWER_WARNING_TYPE_GRADUAL);
    const battery_warn_level_t lvl = is_gradual ? battery_warn_level() : BATTERY_WARN_NONE;
    // The critical stage flashes the voltage and overrides a center-press OSD-off
    // (is_visible) so a dying pack still warns visually.
    // AIRYFIRM V0.6.1: an active battery warning also overrides the profile and
    // the per-element Show setting, for every warning type (Beep included), so
    // no display preference can remove the last visual battery warning.
    const bool warn_active = is_gradual ? (lvl >= BATTERY_WARN_SLOW) : battery_is_low();
    const bool warn_critical = is_gradual ? (lvl == BATTERY_WARN_CRITICAL) : warn_active;
    if (!osd_warning_shown(OSD_GOGGLE_BATTERY_VOLTAGE, bShow, warn_active, warn_critical)) {
        lv_obj_add_flag(g_osd_hdzero.battery_voltage[is_fhd], LV_OBJ_FLAG_HIDDEN);
        return;
    }
    char buf[128];

    battery_get_voltage_str(buf);
    lv_label_set_text(g_osd_hdzero.battery_voltage[is_fhd], buf);

    bool crit_blink = false;
    if (is_gradual) {
        if (lvl == BATTERY_WARN_SUBTLE)
            lv_obj_set_style_text_color(g_osd_hdzero.battery_voltage[is_fhd], lv_color_make(255, 191, 0), 0); // amber
        else if (lvl == BATTERY_WARN_SLOW)
            lv_obj_set_style_text_color(g_osd_hdzero.battery_voltage[is_fhd], lv_color_make(255, 128, 0), 0); // orange
        else if (lvl == BATTERY_WARN_RAPID)
            lv_obj_set_style_text_color(g_osd_hdzero.battery_voltage[is_fhd], lv_color_make(255, 0, 0), 0); // red
        else if (lvl == BATTERY_WARN_CRITICAL)
            lv_obj_set_style_text_color(g_osd_hdzero.battery_voltage[is_fhd], lv_color_make(220, 0, 0), 0); // dark red
        else
            lv_obj_set_style_text_color(g_osd_hdzero.battery_voltage[is_fhd], lv_color_make(255, 255, 255), 0);
        // critical blinks the voltage text to mirror the menu (400 ms phase)
        crit_blink = (lvl == BATTERY_WARN_CRITICAL) && ((lv_tick_get() / 400) % 2);
    } else if (battery_is_low()) {
        lv_obj_set_style_text_color(g_osd_hdzero.battery_voltage[is_fhd], lv_color_make(255, 0, 0), 0);
    } else {
        lv_obj_set_style_text_color(g_osd_hdzero.battery_voltage[is_fhd], lv_color_make(255, 255, 255), 0);
    }

    if (crit_blink)
        lv_obj_add_flag(g_osd_hdzero.battery_voltage[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_clear_flag(g_osd_hdzero.battery_voltage[is_fhd], LV_OBJ_FLAG_HIDDEN);
}

void osd_clock_date_show(bool bShow) {
    if (!bShow || !osd_elem_shown(OSD_GOGGLE_CLOCK_DATE)) {
        lv_obj_add_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_DATE], LV_OBJ_FLAG_HIDDEN);
        return;
    }

    lv_label_set_text(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_DATE], clock_date);
    lv_obj_set_style_text_color(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_DATE], lv_color_make(255, 255, 255), 0);
    lv_obj_clear_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_DATE], LV_OBJ_FLAG_HIDDEN);
}

void osd_clock_time_show(bool bShow) {
    if (!bShow || !osd_elem_shown(OSD_GOGGLE_CLOCK_TIME)) {
        lv_obj_add_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_TIME], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_FORMAT], LV_OBJ_FLAG_HIDDEN);
        return;
    }

    lv_label_set_text(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_TIME], clock_time);
    lv_label_set_text(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_FORMAT], clock_format);
    lv_obj_set_style_text_color(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_TIME], lv_color_make(255, 255, 255), 0);
    lv_obj_set_style_text_color(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_FORMAT], lv_color_make(255, 255, 255), 0);
    lv_obj_clear_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_TIME], LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_FORMAT], LV_OBJ_FLAG_HIDDEN);
}

void osd_clock_show(bool bShow) {
    // Update clock
    rtc_get_clock_osd_str(clock_date, sizeof(clock_date),
                          clock_time, sizeof(clock_time),
                          clock_format, sizeof(clock_format));

    osd_clock_date_show(bShow);
    osd_clock_time_show(bShow);
}

void osd_topfan_show(bool bShow) {
    char buf[128];
    if (!bShow || !osd_elem_shown(OSD_GOGGLE_TOPFAN_SPEED)) {
        lv_obj_add_flag(g_osd_hdzero.topfan_speed[is_fhd], LV_OBJ_FLAG_HIDDEN);
        return;
    }

    if (g_setting.fans.top_speed > 5)
        return;
    osd_resource_path(buf, "fan%d.bmp", is_fhd, fan_speed.top);
    lv_img_set_src(g_osd_hdzero.topfan_speed[is_fhd], buf);
    lv_obj_clear_flag(g_osd_hdzero.topfan_speed[is_fhd], LV_OBJ_FLAG_HIDDEN);
}

void osd_vrxtemp_show() {
    char buf[128];
    if (osd_warning_shown(OSD_GOGGLE_VRX_TEMP, true, g_temperature.is_overheat, g_temperature.is_overheat)) {
        osd_resource_path(buf, "%s", is_fhd, VrxTemp7_gif);
        osd_gif_set_src_cached(g_osd_hdzero.vrx_temp[is_fhd], osd_gif_src_vrx_temp[is_fhd],
                               sizeof(osd_gif_src_vrx_temp[is_fhd]), buf);
        lv_obj_clear_flag(g_osd_hdzero.vrx_temp[is_fhd], LV_OBJ_FLAG_HIDDEN);
    } else
        lv_obj_add_flag(g_osd_hdzero.vrx_temp[is_fhd], LV_OBJ_FLAG_HIDDEN);
}

void osd_vlq_show(bool bShow) {
    char buf[128];
    if (!bShow || !osd_elem_shown(OSD_GOGGLE_VLQ)) {
        lv_obj_add_flag(g_osd_hdzero.vlq[is_fhd], LV_OBJ_FLAG_HIDDEN);
        return;
    }

    if (link_quality > 8)
        return;
    if (rx_status[0].rx_valid || rx_status[1].rx_valid) {
        osd_resource_path(buf, "VLQ%d.bmp", is_fhd, link_quality + 1);
    } else {
        osd_resource_path(buf, "%s", is_fhd, "VLQ1.bmp");
    }

    lv_img_set_src(g_osd_hdzero.vlq[is_fhd], buf);
    lv_obj_clear_flag(g_osd_hdzero.vlq[is_fhd], LV_OBJ_FLAG_HIDDEN);
}

void osd_analog_rssi_update_location() {
    if (g_setting.osd.embedded_mode == EMBEDDED_4x3)
        lv_obj_set_pos(analog_rssi_bar, g_setting.osd.element[OSD_GOGGLE_ANALOG_RSSI].position.mode_4_3.x, g_setting.osd.element[OSD_GOGGLE_ANALOG_RSSI].position.mode_4_3.y);
    else
        lv_obj_set_pos(analog_rssi_bar, g_setting.osd.element[OSD_GOGGLE_ANALOG_RSSI].position.mode_16_9.x, g_setting.osd.element[OSD_GOGGLE_ANALOG_RSSI].position.mode_16_9.y);
}

void osd_analog_rssi_create() {

    pthread_mutex_lock(&lvgl_mutex);
    analog_rssi_bar = lv_bar_create(scr_osd[0]);
    lv_obj_set_size(analog_rssi_bar, 128, 16);

    osd_analog_rssi_update_location();

    lv_bar_set_value(analog_rssi_bar, 75, LV_ANIM_OFF);
    lv_obj_set_style_border_width(analog_rssi_bar, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(analog_rssi_bar, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(analog_rssi_bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(analog_rssi_bar, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(analog_rssi_bar, lv_color_hex(0x404040), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(analog_rssi_bar, lv_color_hex(0x00FF00), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(analog_rssi_bar, lv_color_hex(0x202020), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(analog_rssi_bar, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_add_flag(analog_rssi_bar, LV_OBJ_FLAG_HIDDEN);

    pthread_mutex_unlock(&lvgl_mutex);
}

void osd_analog_rssi_show(bool bShow) {
    char buf[128];
    // static uint8_t cnt = 0;

    if (!bShow || !osd_elem_shown(OSD_GOGGLE_ANALOG_RSSI)) {
        lv_obj_add_flag(analog_rssi_bar, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    lv_obj_clear_flag(analog_rssi_bar, LV_OBJ_FLAG_HIDDEN);

    int rssi_volt_mv;

    if (g_setting.analog_rssi.calib_min == g_setting.analog_rssi.calib_max)
        rssi_volt_mv = 0;
    else {
        rssi_volt_mv = rtc6715.rssi;
        if (rssi_volt_mv <= g_setting.analog_rssi.calib_min)
            rssi_volt_mv = 0;
        else if (rssi_volt_mv >= g_setting.analog_rssi.calib_max)
            rssi_volt_mv = 100;
        else
            rssi_volt_mv = (rssi_volt_mv - g_setting.analog_rssi.calib_min) * 100 / (g_setting.analog_rssi.calib_max - g_setting.analog_rssi.calib_min);
    }

    lv_bar_set_value(analog_rssi_bar, rssi_volt_mv, LV_ANIM_OFF);
}

///////////////////////////////////:////////////////////////////////////////////
// OSD channel
// channel_osd_mode
//  = 0x80 | Channel
//  = 0x00 | Channel Show Time
uint8_t channel_osd_mode;
uint8_t channel_osd_sent;
uint8_t channel_osd_preview_proto = 0;
uint8_t channel_osd_preview_band = 0xFF;

char *channel2str(uint8_t is_hdzero, uint8_t is_lowband, uint8_t channel) // channel=[1:18]
{
    static char unknown_channel_name[] = "--";
    static char *hdzero_channel_name[2][BASE_CH_NUM] = {
        {"R1", "R2", "R3", "R4", "R5", "R6", "R7", "R8", "E1", "F1", "F2", "F4"},
        {"L1", "L2", "L3", "L4", "L5", "L6", "L7", "L8", "  ", "  ", "  ", "  "},
    };

    static char *analog_channel_name[48] = {
        "A1", "A2", "A3", "A4", "A5", "A6", "A7", "A8",
        "B1", "B2", "B3", "B4", "B5", "B6", "B7", "B8",
        "E1", "E2", "E3", "E4", "E5", "E6", "E7", "E8",
        "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8",
        "R1", "R2", "R3", "R4", "R5", "R6", "R7", "R8",
        "L1", "L2", "L3", "L4", "L5", "L6", "L7", "L8"};

    if (is_hdzero) {
        if (is_lowband > 1)
            return unknown_channel_name;
        // Bound by the requested band, not the global setting: Lowband has 8
        // named channels (L1-L8), Raceband has BASE_CH_NUM (R1-R8,E1,F1,F2,F4).
        // Using the passed is_lowband lets cross-band previews (BoxPro dial)
        // format correctly even when the live band differs. For callers that
        // pass the current band this is identical to the old HDZERO_CHANNEL_NUM.
        uint8_t maxch = is_lowband ? 8 : BASE_CH_NUM;
        if ((channel > 0) && (channel <= maxch))
            return hdzero_channel_name[is_lowband][channel - 1];
        else
            return hdzero_channel_name[is_lowband][0];
    } else {
        if (channel == 0 || channel > ANALOG_CHANNEL_NUM)
            return unknown_channel_name;
        return analog_channel_name[channel - 1];
    }
}

char *channel2str_tagged(int protocol, uint8_t channel_index) {
    static char buf[16];
    char *base;
    if (protocol == 1 /* PROTOCOL_HDZ */) {
        uint8_t band = g_setting.source.hdzero_band;
        base = channel2str(1, band, channel_index);
        // "Dual" when this frequency also carries an analog channel (e.g.
        // "R1/Dual"); plain "HDZ" for HDZ-only frequencies (Lowband).
        const char *tag = scan_hdz_is_dual((int8_t)band, (int8_t)channel_index - 1)
                              ? "Dual" : "HDZ";
        snprintf(buf, sizeof(buf), "%s/%s", base, tag);
    } else if (protocol == 2 /* PROTOCOL_ANALOG */) {
        base = channel2str(0, 0, channel_index);
        const char *tag = scan_analog_is_dual((int8_t)channel_index - 1)
                              ? "Dual" : "ANA";
        snprintf(buf, sizeof(buf), "%s/%s", base, tag);
    } else {
        snprintf(buf, sizeof(buf), "----");
    }
    return buf;
}

// Set while an auto-detect probe / Auto-BW settle is in flight
// (osd_detecting_show(true)).
static bool osd_detecting = false;

void osd_channel_show(bool bShow) {
    uint8_t ch;
    lv_color_t color;
    char buf[32];

    // An auto-detect probe is in flight: replace the channel tag with a
    // "Detecting..." status in the same style as the red "To R1/Dual?"
    // preview, and keep it up until osd_detecting_show(false) drops the flag.
    if (osd_detecting) {
        lv_label_set_text(g_osd_hdzero.channel[is_fhd], "  Detecting...  ");
        lv_obj_set_style_text_color(g_osd_hdzero.channel[is_fhd], lv_color_make(0xFF, 0x20, 0x20), 0);
        lv_obj_set_style_bg_opa(g_osd_hdzero.channel[is_fhd], LV_OPA_100, 0);
        lv_obj_clear_flag(g_osd_hdzero.channel[is_fhd], LV_OBJ_FLAG_HIDDEN);
        return;
    }

    if (channel_osd_mode & 0x80) {
        ch = channel_osd_mode & 0x7F;
        color = lv_color_make(0xFF, 0x20, 0x20);
        // For auto-detect previews, channel_osd_preview_proto overrides the
        // source-based namespace so cross-protocol entries still render text.
        // Tag the preview with /HDZ or /ANA so the user can tell which
        // protocol they're about to switch to.
        bool preview_is_hdz;
        if (channel_osd_preview_proto == 1) {
            preview_is_hdz = true;
        } else if (channel_osd_preview_proto == 2) {
            preview_is_hdz = false;
        } else if (channel_osd_preview_proto == 3) {
            preview_is_hdz = true; // Dual: HDZ-named (same name in both)
        } else {
            preview_is_hdz = (g_source_info.source == SOURCE_HDZERO);
        }
        uint8_t preview_band = (channel_osd_preview_band == 0xFF)
                                   ? g_setting.source.hdzero_band
                                   : channel_osd_preview_band;
        if (channel_osd_preview_proto != 0) {
            const char *tag = (channel_osd_preview_proto == 3)
                                  ? "Dual"
                                  : (preview_is_hdz ? "HDZ" : "ANA");
            snprintf(buf, sizeof(buf), "  To %s/%s?  ",
                     channel2str(preview_is_hdz, preview_band, ch), tag);
        } else {
            snprintf(buf, sizeof(buf), "  To %s?  ",
                     channel2str(preview_is_hdz, preview_band, ch));
        }
        lv_obj_set_style_bg_opa(g_osd_hdzero.channel[is_fhd], LV_OPA_100, 0);
    } else {
        if (g_source_info.source == SOURCE_HDZERO) {
            ch = g_setting.scan.channel & 0x7F;
        } else {
#if defined(HDZGOGGLE2) || defined(HDZBOXPRO)
            if (g_source_info.source == SOURCE_AV_MODULE) {
#if defined(HDZGOGGLE2)
                // The Expansion module is tuned by its own controls, so the
                // stored analog channel says nothing about what it is actually
                // receiving. Hide the tag rather than present a guess as fact;
                // the analog RSSI bar is hidden here for the same reason. Dual
                // always drives the Built-in receiver, so it keeps its tag.
                if (g_setting.source.analog_module == SETTING_SOURCES_ANALOG_MODULE_EXTERNAL &&
                    !g_setting.source.auto_protocol_detect) {
                    bShow = false;
                } else
#endif
                {
                    ch = g_setting.source.analog_channel & 0x7F;
                }
            } else {
                bShow = false;
            }
#elif defined(HDZGOGGLE)
            bShow = false;
#endif
        }

        if (bShow) {
            color = lv_color_make(0xFF, 0xFF, 0xFF);
            snprintf(buf, sizeof(buf), "CH:%s", channel2str(g_source_info.source == SOURCE_HDZERO, g_setting.source.hdzero_band, ch));
            lv_obj_set_style_bg_opa(g_osd_hdzero.channel[is_fhd], 0, 0);
        }
    }

    // The tag is up for a few seconds after a change only (channel_osd_mode).
    // The Canopy hides the goggle's permanent elements, but without this answer
    // to the dial a channel change could not be confirmed there.
    const bool tag = osd_elem_shown(OSD_GOGGLE_CHANNEL) || airy_canopy_on();
    if (channel_osd_mode & 0x80 || (bShow && channel_osd_mode && tag)) {
        lv_label_set_text(g_osd_hdzero.channel[is_fhd], buf);
        lv_obj_set_style_text_color(g_osd_hdzero.channel[is_fhd], color, 0);
        lv_obj_clear_flag(g_osd_hdzero.channel[is_fhd], LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(g_osd_hdzero.channel[is_fhd], LV_OBJ_FLAG_HIDDEN);
    }

    // This confirmation is independent of the channel OSD visibility toggle.
    // It is only raised after msp_channel_update() confirms a real send.
    if (channel_osd_sent) {
        bool const is_hdz = g_source_info.source == SOURCE_HDZERO;
        uint8_t const sent_channel = (is_hdz ? g_setting.scan.channel
                                             : g_setting.source.analog_channel) & 0x7F;
        if (g_setting.elrs.vtx_sent_style == SETTING_VTX_SENT_STYLE_SUBTLE) {
            lv_label_set_text(g_osd_hdzero.vtx_sent[is_fhd], "VTX SENT");
            lv_obj_set_style_bg_opa(g_osd_hdzero.vtx_sent[is_fhd], LV_OPA_TRANSP, 0);
            lv_obj_set_style_text_color(g_osd_hdzero.vtx_sent[is_fhd], lv_color_make(0x00, 0xB0, 0x00), 0);
        } else {
            snprintf(buf, sizeof(buf), "  %s  VTX SENT  ",
                     channel2str(is_hdz, g_setting.source.hdzero_band, sent_channel));
            lv_label_set_text(g_osd_hdzero.vtx_sent[is_fhd], buf);
            lv_obj_set_style_bg_opa(g_osd_hdzero.vtx_sent[is_fhd], LV_OPA_100, 0);
            lv_obj_set_style_text_color(g_osd_hdzero.vtx_sent[is_fhd], lv_color_make(0x00, 0xFF, 0x00), 0);
        }
        lv_obj_clear_flag(g_osd_hdzero.vtx_sent[is_fhd], LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(g_osd_hdzero.vtx_sent[is_fhd], LV_OBJ_FLAG_HIDDEN);
    }
}

bool osd_is_detecting(void) {
    return osd_detecting;
}

// Tag the channel OSD element "Detecting..." (see osd_channel_show) while an
// auto-detect probe or Auto-BW settle is in flight, and disable dial channel
// selection (tune_channel checks osd_is_detecting). Paints synchronously
// (lv_refr_now) so the tag shows BEFORE the caller's blocking open/probe. The
// bw-reacquire watchdog calls this from a background thread, but always while
// holding lvgl_mutex. (There used to be a fullscreen black mask here hiding
// the baseband reset's green flash; it could not reliably occlude the live
// plane and is gone -- the tag alone explains the flash.)
void osd_detecting_show(bool on) {
    osd_detecting = on;
    osd_channel_show(true); // repaint the channel tag for the detecting state
    lv_refr_now(NULL);
}

static void osd_object_set_pos(uint8_t fhd, lv_obj_t *obj, setting_osd_goggle_element_positions_t *pos) {
    int x = (g_setting.osd.embedded_mode == EMBEDDED_16x9) ? pos->mode_16_9.x : pos->mode_4_3.x;
    int y = (g_setting.osd.embedded_mode == EMBEDDED_16x9) ? pos->mode_16_9.y : pos->mode_4_3.y;

    if (fhd) {
        x += x >> 1;
        y += y >> 1;
    }
    lv_obj_set_pos(obj, x, y);
}

static void osd_object_create_gif(uint8_t fhd, lv_obj_t **obj, const char *img, setting_osd_goggle_element_positions_t *pos, lv_obj_t *so) {
    *obj = lv_gif_create(so);
    lv_gif_set_src(*obj, img);
    if (fhd)
        lv_obj_set_size(*obj, 54, 54);
    else
        lv_obj_set_size(*obj, 36, 36);
    osd_object_set_pos(fhd, *obj, pos);
}

static void osd_object_create_img(uint8_t fhd, lv_obj_t **obj, const char *img, setting_osd_goggle_element_positions_t *pos, lv_obj_t *so) {
    *obj = lv_img_create(so);
    lv_img_set_src(*obj, img);
    if (fhd)
        lv_obj_set_size(*obj, 54, 54);
    else
        lv_obj_set_size(*obj, 36, 36);
    osd_object_set_pos(fhd, *obj, pos);
}

static void osd_object_create_label(uint8_t fhd, lv_obj_t **obj, char *text, setting_osd_goggle_element_positions_t *pos, lv_obj_t *so) {
    *obj = lv_label_create(so);
    lv_label_set_text(*obj, text);
    osd_object_set_pos(fhd, *obj, pos);

    lv_obj_set_style_text_color(*obj, lv_color_make(255, 255, 255), 0);

    switch (g_fc_variant_type) {
    case FC_VARIANT_ARDU:
    case FC_VARIANT_BTFL:
    case FC_VARIANT_EMUF:
    case FC_VARIANT_INAV:
        lv_obj_set_style_text_font(*obj, &conthrax_26, 0);
        break;
    case FC_VARIANT_QUIC:
        lv_obj_set_style_text_font(*obj, &robotomono_26, 0);
        break;
    default:
        lv_obj_set_style_text_font(*obj, &lv_font_montserrat_26, 0);
        break;
    }
}

bool osd_goggle_warning_on(void) {
    const lv_obj_t *b = g_osd_hdzero.battery_low[is_fhd], *t = g_osd_hdzero.vrx_temp[is_fhd];
    /* Until the first reading after power-on the voltage is 0: no warning yet. */
    const bool read = battery_get_millivolts(false) > 3000;
    return (read && b && !lv_obj_has_flag(b, LV_OBJ_FLAG_HIDDEN)) || (t && !lv_obj_has_flag(t, LV_OBJ_FLAG_HIDDEN));
}

void osd_show(bool show) {
    if (show)
        lv_obj_clear_flag(scr_osd[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else {
        lv_obj_add_flag(scr_osd[0], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(scr_osd[1], LV_OBJ_FLAG_HIDDEN);
    }
}

uint8_t RSSI2Ant(uint8_t rssi) {
    uint8_t ret, thr[5] = {0x10, 0x30, 0x50, 0x70, 0x90};

    if (rssi < thr[0])
        ret = 6;
    else if (rssi < thr[1])
        ret = 5;
    else if (rssi < thr[2])
        ret = 4;
    else if (rssi < thr[3])
        ret = 3;
    else if (rssi < thr[4])
        ret = 2;
    else
        ret = 1;

    return ret;
}

bool fhd_change() {
    if (fhd_req) {
        osd_show(false);

#if defined(HDZGOGGLE) || defined(HDZGOGGLE2)
        if (fhd_req == 1) {
            lvgl_switch_to_1080p();
            osd_fhd(1);
            // LOGI("fhd_change to 1080p");
        } else {
            lvgl_switch_to_720p();
            osd_fhd(0);
            // LOGI("fhd_change to 720p");
        }
#elif defined(HDZBOXPRO)
        lvgl_switch_to_720p();
        osd_fhd(0);
        // LOGI("fhd_change to 720p");
#endif

        osd_clear();
        osd_show(true);
        lv_timer_handler();
        fhd_req = 0;
        return true;
    }
    return false;
}

void osd_show_all_elements() {
    if (g_setting.osd.element[OSD_GOGGLE_CLOCK_DATE].show)
        lv_obj_clear_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_DATE], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_DATE], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_CLOCK_TIME].show) {
        lv_obj_clear_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_TIME], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_FORMAT], LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_TIME], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_osd_hdzero.clock[is_fhd][OSD_CLOCK_FORMAT], LV_OBJ_FLAG_HIDDEN);
    }

    if (g_setting.osd.element[OSD_GOGGLE_TOPFAN_SPEED].show)
        lv_obj_clear_flag(g_osd_hdzero.topfan_speed[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.topfan_speed[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_BATTERY_LOW].show)
        lv_obj_clear_flag(g_osd_hdzero.battery_low[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.battery_low[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_BATTERY_VOLTAGE].show)
        lv_obj_clear_flag(g_osd_hdzero.battery_voltage[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.battery_voltage[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_VTX_TEMP].show)
        lv_obj_clear_flag(g_osd_hdzero.vtx_temp[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.vtx_temp[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_VRX_TEMP].show)
        lv_obj_clear_flag(g_osd_hdzero.vrx_temp[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.vrx_temp[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_LATENCY_LOCK].show)
        lv_obj_clear_flag(g_osd_hdzero.latency_lock[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.latency_lock[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_CHANNEL].show)
        lv_obj_clear_flag(g_osd_hdzero.channel[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.channel[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_SD_REC].show)
        lv_obj_clear_flag(g_osd_hdzero.sd_rec[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.sd_rec[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_VLQ].show)
        lv_obj_clear_flag(g_osd_hdzero.vlq[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.vlq[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_ANT0].show)
        lv_obj_clear_flag(g_osd_hdzero.ant0[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.ant0[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_ANT1].show)
        lv_obj_clear_flag(g_osd_hdzero.ant1[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.ant1[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_ANT2].show)
        lv_obj_clear_flag(g_osd_hdzero.ant2[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.ant2[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_ANT3].show)
        lv_obj_clear_flag(g_osd_hdzero.ant3[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.ant3[is_fhd], LV_OBJ_FLAG_HIDDEN);

#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    if (osd_element_preview_analog) {
        // analog source: HDZero-only elements are not drawn
        lv_obj_add_flag(g_osd_hdzero.vtx_temp[is_fhd], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_osd_hdzero.vlq[is_fhd], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_osd_hdzero.ant0[is_fhd], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_osd_hdzero.ant1[is_fhd], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_osd_hdzero.ant2[is_fhd], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_osd_hdzero.ant3[is_fhd], LV_OBJ_FLAG_HIDDEN);
    }

    if (osd_element_preview_analog && g_setting.osd.element[OSD_GOGGLE_ANALOG_RSSI].show) {
        // dummy value so the bar is visible while positioning
        lv_bar_set_value(analog_rssi_bar, 75, LV_ANIM_OFF);
        lv_obj_clear_flag(analog_rssi_bar, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(analog_rssi_bar, LV_OBJ_FLAG_HIDDEN);
    }
#endif

    if (!g_setting.storage.selftest)
        return;

    if (g_setting.osd.element[OSD_GOGGLE_TEMP_TOP].show)
        lv_obj_clear_flag(g_osd_hdzero.osd_tempe[is_fhd][0], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.osd_tempe[is_fhd][0], LV_OBJ_FLAG_HIDDEN);

#if defined(HDZGOGGLE) || defined(HDZGOGGLE2)
    if (g_setting.osd.element[OSD_GOGGLE_TEMP_LEFT].show)
        lv_obj_clear_flag(g_osd_hdzero.osd_tempe[is_fhd][1], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.osd_tempe[is_fhd][1], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.osd.element[OSD_GOGGLE_TEMP_RIGHT].show)
        lv_obj_clear_flag(g_osd_hdzero.osd_tempe[is_fhd][2], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.osd_tempe[is_fhd][2], LV_OBJ_FLAG_HIDDEN);
#elif defined(HDZBOXPRO)

#endif
}

void osd_elements_set_dummy_sources() {
    char buf[128];

    osd_resource_path(buf, "%s", is_fhd, VtxTemp1_bmp);
    lv_img_set_src(g_osd_hdzero.vtx_temp[is_fhd], buf);

    osd_resource_path(buf, "%s", is_fhd, ant2_bmp);
    lv_img_set_src(g_osd_hdzero.ant0[is_fhd], buf);

    osd_resource_path(buf, "%s", is_fhd, ant3_bmp);
    lv_img_set_src(g_osd_hdzero.ant1[is_fhd], buf);

    osd_resource_path(buf, "%s", is_fhd, ant4_bmp);
    lv_img_set_src(g_osd_hdzero.ant2[is_fhd], buf);

    osd_resource_path(buf, "%s", is_fhd, ant5_bmp);
    lv_img_set_src(g_osd_hdzero.ant3[is_fhd], buf);

    osd_resource_path(buf, "%s", is_fhd, recording_bmp);
    lv_img_set_src(g_osd_hdzero.sd_rec[is_fhd], buf);

    osd_resource_path(buf, "%s", is_fhd, VLQ9_bmp);
    lv_img_set_src(g_osd_hdzero.vlq[is_fhd], buf);

    osd_resource_path(buf, "%s", is_fhd, fan5_bmp);
    lv_img_set_src(g_osd_hdzero.topfan_speed[is_fhd], buf);
}

#define FC_OSD_CHECK_PERIOD 200 // 25ms
void osd_hdzero_update(void) {
    char buf[128], i;

    if (g_osd_update_cnt < FC_OSD_CHECK_PERIOD)
        g_osd_update_cnt++;
    else if (g_osd_update_cnt == FC_OSD_CHECK_PERIOD) {
        osd_clear();
        g_osd_update_cnt++;
    }

    if (fhd_change())
        return;

    // if the user is in the osd element position settings, show all elements
    if (g_app_state == APP_STATE_OSD_ELEMENT_PREV) {
        // show actual value so text length is correct, to make it easier to position
        osd_battery_voltage_show(true);

        // show actual date/time/format, to make it easier to position
        osd_clock_show(true);

        // some elements might not be visible, set dummy sources to show them
        osd_elements_set_dummy_sources();
        osd_show_all_elements();
        airy_diag_overlay_hide();
        return;
    }

    bool source_is_hdzero = (g_source_info.source == SOURCE_HDZERO);
    bool source_is_analog = (g_source_info.source == SOURCE_AV_MODULE);
    bool showRXOSD = false;

#if defined(HDZGOGGLE)
    if (source_is_hdzero) {
        showRXOSD = g_setting.osd.is_visible;
    }
#elif defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    if (source_is_hdzero || source_is_analog) {
        showRXOSD = g_setting.osd.is_visible;
    }
#endif

    osd_rec_show(g_setting.osd.is_visible);
    osd_llock_show(g_setting.osd.is_visible);
    osd_topfan_show(g_setting.osd.is_visible);
    osd_battery_voltage_show(g_setting.osd.is_visible);
    osd_clock_show(g_setting.osd.is_visible);

    // Throttled because it only decides show/hide; the GIF animates on its own
    // timer now rather than being restarted from here.
    if (gif_cnt % 10 == 0) {
        osd_vrxtemp_show();
    }

    if (showRXOSD && source_is_hdzero && g_osd_hdzero.vtx_temp[is_fhd]) {
        if (vtxTempInfo & 0x80) {
            i = vtxTempInfo & 0xF;
            if (i == 0)
                i = 1;
            else if (i > 8)
                i = 8;
            osd_resource_path(buf, "VtxTemp%d.bmp", is_fhd, i);
        } else {
            osd_resource_path(buf, "%s", is_fhd, blank_bmp);
        }
        lv_img_set_src(g_osd_hdzero.vtx_temp[is_fhd], buf);
    }

    if (showRXOSD && source_is_hdzero && osd_elem_shown(OSD_GOGGLE_VTX_TEMP))
        lv_obj_clear_flag(g_osd_hdzero.vtx_temp[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.vtx_temp[is_fhd], LV_OBJ_FLAG_HIDDEN);

    osd_channel_show(showRXOSD);
    osd_vlq_show(showRXOSD && source_is_hdzero);

#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    // The RSSI bar reflects the Built-in receiver (rtc6715.rssi); it is
    // meaningless for the Expansion module (whose RSSI we don't read), so hide
    // it unless the Built-in module is the active analog receiver. Dual
    // (auto_protocol_detect) always uses the Built-in receiver, so show it
    // there too.
    osd_analog_rssi_show(showRXOSD && source_is_analog &&
                         (g_setting.source.analog_module == SETTING_SOURCES_ANALOG_MODULE_INTERNAL ||
                          g_setting.source.auto_protocol_detect));
#elif defined(HDZGOGGLE)

#endif

    // Throttled for the same reason as the VRX-temp GIF above; this also sets
    // the cadence at which the gradual-warning blink phase is re-evaluated.
    if (gif_cnt % 10 == 0) {
        osd_battery_low_show();
    }

    osd_resource_path(buf, "ant%d.bmp", is_fhd, RSSI2Ant(rx_status[0].rx_rssi[1]));
    lv_img_set_src(g_osd_hdzero.ant0[is_fhd], buf);

    osd_resource_path(buf, "ant%d.bmp", is_fhd, RSSI2Ant(rx_status[0].rx_rssi[0]));
    lv_img_set_src(g_osd_hdzero.ant1[is_fhd], buf);

    osd_resource_path(buf, "ant%d.bmp", is_fhd, RSSI2Ant(rx_status[1].rx_rssi[1]));
    lv_img_set_src(g_osd_hdzero.ant2[is_fhd], buf);

    osd_resource_path(buf, "ant%d.bmp", is_fhd, RSSI2Ant(rx_status[1].rx_rssi[0]));
    lv_img_set_src(g_osd_hdzero.ant3[is_fhd], buf);

    if (showRXOSD && source_is_hdzero && osd_elem_shown(OSD_GOGGLE_ANT0))
        lv_obj_clear_flag(g_osd_hdzero.ant0[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.ant0[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (showRXOSD && source_is_hdzero && osd_elem_shown(OSD_GOGGLE_ANT1))
        lv_obj_clear_flag(g_osd_hdzero.ant1[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.ant1[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (showRXOSD && source_is_hdzero && osd_elem_shown(OSD_GOGGLE_ANT2))
        lv_obj_clear_flag(g_osd_hdzero.ant2[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.ant2[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (showRXOSD && source_is_hdzero && osd_elem_shown(OSD_GOGGLE_ANT3))
        lv_obj_clear_flag(g_osd_hdzero.ant3[is_fhd], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(g_osd_hdzero.ant3[is_fhd], LV_OBJ_FLAG_HIDDEN);

    if (g_setting.storage.selftest) {
        snprintf(buf, sizeof(buf), "T:%d-%d", fan_speed.top, g_temperature.top / 10);
        lv_label_set_text(g_osd_hdzero.osd_tempe[is_fhd][0], buf);
#if defined(HDZGOGGLE) || defined(HDZGOGGLE2)
        snprintf(buf, sizeof(buf), "L:%d-%d", fan_speed.left, g_temperature.left / 10);
        lv_label_set_text(g_osd_hdzero.osd_tempe[is_fhd][1], buf);

        snprintf(buf, sizeof(buf), "R:%d-%d", fan_speed.right, g_temperature.right / 10);
        lv_label_set_text(g_osd_hdzero.osd_tempe[is_fhd][2], buf);
#elif defined(HDZBOXPRO)

#endif
    }

    // AIRYFIRM Live Diagnostics (no-op while Off; throttled while On).
    airy_diag_overlay_update(is_fhd, g_setting.osd.is_visible);
}

bool osd_is_layer(const lv_obj_t *obj) {
    return obj && (obj == scr_osd[0] || obj == scr_osd[1]);
}

int osd_clear(void) {
    clear_screen();
    elrs_clear_osd();
    osd_signal_update();
    return 0;
}

static int draw_osd_on_screen(uint8_t row, uint8_t col) {
    pthread_mutex_lock(&lvgl_mutex);
    int index = osd_buf_shadow[row][col];
    if (is_fhd)
        lv_img_set_src(img_arr[is_fhd][row][col], &osd_font_fhd.data[index]);
    else
        lv_img_set_src(img_arr[is_fhd][row][col], &osd_font_hd.data[index]);
    pthread_mutex_unlock(&lvgl_mutex);

    return 0;
}

static void embedded_osd_init(uint8_t fhd) {
    char buf[128];
    lv_obj_t *so;

    fhd &= 1;
    so = scr_osd[fhd];

    osd_resource_path(buf, "%s", is_fhd, fan1_bmp);
    osd_object_create_img(fhd, &g_osd_hdzero.topfan_speed[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_TOPFAN_SPEED].position, so);

    osd_resource_path(buf, "%s", is_fhd, VtxTemp1_bmp);
    osd_object_create_img(fhd, &g_osd_hdzero.vtx_temp[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_VTX_TEMP].position, so);

    osd_resource_path(buf, "%s", is_fhd, lowBattery_gif);
    osd_object_create_gif(fhd, &g_osd_hdzero.battery_low[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_BATTERY_LOW].position, so);

    osd_object_create_label(fhd, &g_osd_hdzero.battery_voltage[fhd], "1S 0.0V", &g_setting.osd.element[OSD_GOGGLE_BATTERY_VOLTAGE].position, so);
    lv_obj_set_style_bg_color(g_osd_hdzero.battery_voltage[fhd], lv_color_hex(0x010101), LV_PART_MAIN);

    osd_resource_path(buf, "%s", is_fhd, VrxTemp7_gif);
    osd_object_create_gif(fhd, &g_osd_hdzero.vrx_temp[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_VRX_TEMP].position, so);

    osd_resource_path(buf, "%s", is_fhd, LLOCK_bmp);
    osd_object_create_img(fhd, &g_osd_hdzero.latency_lock[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_LATENCY_LOCK].position, so);

    osd_object_create_label(fhd, &g_osd_hdzero.clock[fhd][OSD_CLOCK_DATE], clock_date, &g_setting.osd.element[OSD_GOGGLE_CLOCK_DATE].position, so);
    lv_obj_set_style_bg_color(g_osd_hdzero.clock[fhd][OSD_CLOCK_DATE], lv_color_hex(0x010101), LV_PART_MAIN);

    osd_object_create_label(fhd, &g_osd_hdzero.clock[fhd][OSD_CLOCK_TIME], clock_time, &g_setting.osd.element[OSD_GOGGLE_CLOCK_TIME].position, so);
    lv_obj_set_style_bg_color(g_osd_hdzero.clock[fhd][OSD_CLOCK_TIME], lv_color_hex(0x010101), LV_PART_MAIN);

    // Bind Clock Format Offset to Time
    setting_osd_goggle_element_positions_t position = g_setting.osd.element[OSD_GOGGLE_CLOCK_TIME].position;
    position.mode_4_3.x += clock_format_offsets[is_fhd];
    position.mode_16_9.x += clock_format_offsets[is_fhd];
    osd_object_create_label(fhd, &g_osd_hdzero.clock[fhd][OSD_CLOCK_FORMAT], clock_format, &position, so);
    lv_obj_set_style_bg_color(g_osd_hdzero.clock[fhd][OSD_CLOCK_FORMAT], lv_color_hex(0x010101), LV_PART_MAIN);

    osd_object_create_label(fhd, &g_osd_hdzero.channel[fhd], "CH:-- ", &g_setting.osd.element[OSD_GOGGLE_CHANNEL].position, so);
    lv_obj_set_style_bg_color(g_osd_hdzero.channel[fhd], lv_color_hex(0x010101), LV_PART_MAIN);
    lv_obj_set_style_radius(g_osd_hdzero.channel[fhd], 50, 0);
    channel_osd_mode = 0;

    osd_object_create_label(fhd, &g_osd_hdzero.vtx_sent[fhd], "", &g_setting.osd.element[OSD_GOGGLE_CHANNEL].position, so);
    lv_obj_set_style_bg_color(g_osd_hdzero.vtx_sent[fhd], lv_color_hex(0x010101), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(g_osd_hdzero.vtx_sent[fhd], LV_OPA_100, 0);
    lv_obj_set_style_radius(g_osd_hdzero.vtx_sent[fhd], 50, 0);
    lv_obj_set_style_text_color(g_osd_hdzero.vtx_sent[fhd], lv_color_make(0x00, 0xFF, 0x00), 0);
    lv_obj_align(g_osd_hdzero.vtx_sent[fhd], LV_ALIGN_TOP_MID, 0, fhd ? 90 : 60);
    lv_obj_add_flag(g_osd_hdzero.vtx_sent[fhd], LV_OBJ_FLAG_HIDDEN);

    osd_resource_path(buf, "%s", is_fhd, noSdcard_bmp);
    osd_object_create_img(fhd, &g_osd_hdzero.sd_rec[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_SD_REC].position, so);

    osd_resource_path(buf, "%s", is_fhd, VLQ1_bmp);
    osd_object_create_img(fhd, &g_osd_hdzero.vlq[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_VLQ].position, so);

    osd_resource_path(buf, "%s", is_fhd, ant1_bmp);
    osd_object_create_img(fhd, &g_osd_hdzero.ant0[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_ANT0].position, so);
    osd_object_create_img(fhd, &g_osd_hdzero.ant1[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_ANT1].position, so);
    osd_object_create_img(fhd, &g_osd_hdzero.ant2[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_ANT2].position, so);
    osd_object_create_img(fhd, &g_osd_hdzero.ant3[fhd], buf, &g_setting.osd.element[OSD_GOGGLE_ANT3].position, so);

    if (g_setting.storage.selftest) {
        osd_object_create_label(fhd, &g_osd_hdzero.osd_tempe[fhd][0], "TOP:-.- oC", &g_setting.osd.element[OSD_GOGGLE_TEMP_TOP].position, so);
#if defined(HDZGOGGLE) || defined(HDZGOGGLE2)
        osd_object_create_label(fhd, &g_osd_hdzero.osd_tempe[fhd][1], "LEFT:-.- oC", &g_setting.osd.element[OSD_GOGGLE_TEMP_LEFT].position, so);
        osd_object_create_label(fhd, &g_osd_hdzero.osd_tempe[fhd][2], "RIGHT:-.- oC", &g_setting.osd.element[OSD_GOGGLE_TEMP_RIGHT].position, so);
#elif defined(HDZBOXPRO)

#endif
    }
}

void osd_update_element_positions() {
    osd_object_set_pos(is_fhd, g_osd_hdzero.topfan_speed[is_fhd], &g_setting.osd.element[OSD_GOGGLE_TOPFAN_SPEED].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.vtx_temp[is_fhd], &g_setting.osd.element[OSD_GOGGLE_VTX_TEMP].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.battery_low[is_fhd], &g_setting.osd.element[OSD_GOGGLE_BATTERY_LOW].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.battery_voltage[is_fhd], &g_setting.osd.element[OSD_GOGGLE_BATTERY_VOLTAGE].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.vrx_temp[is_fhd], &g_setting.osd.element[OSD_GOGGLE_VRX_TEMP].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.latency_lock[is_fhd], &g_setting.osd.element[OSD_GOGGLE_LATENCY_LOCK].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.sd_rec[is_fhd], &g_setting.osd.element[OSD_GOGGLE_SD_REC].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.vlq[is_fhd], &g_setting.osd.element[OSD_GOGGLE_VLQ].position);

    osd_object_set_pos(is_fhd, g_osd_hdzero.clock[is_fhd][OSD_CLOCK_DATE], &g_setting.osd.element[OSD_GOGGLE_CLOCK_DATE].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.clock[is_fhd][OSD_CLOCK_TIME], &g_setting.osd.element[OSD_GOGGLE_CLOCK_TIME].position);
    setting_osd_goggle_element_positions_t position = g_setting.osd.element[OSD_GOGGLE_CLOCK_TIME].position;
    position.mode_4_3.x += clock_format_offsets[is_fhd];
    position.mode_16_9.x += clock_format_offsets[is_fhd];
    osd_object_set_pos(is_fhd, g_osd_hdzero.clock[is_fhd][OSD_CLOCK_FORMAT], &position);

    osd_object_set_pos(is_fhd, g_osd_hdzero.channel[is_fhd], &g_setting.osd.element[OSD_GOGGLE_CHANNEL].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.ant0[is_fhd], &g_setting.osd.element[OSD_GOGGLE_ANT0].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.ant1[is_fhd], &g_setting.osd.element[OSD_GOGGLE_ANT1].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.ant2[is_fhd], &g_setting.osd.element[OSD_GOGGLE_ANT2].position);
    osd_object_set_pos(is_fhd, g_osd_hdzero.ant3[is_fhd], &g_setting.osd.element[OSD_GOGGLE_ANT3].position);

#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    osd_analog_rssi_update_location();
#elif defined(HDZGOGGLE)

#endif

    if (g_setting.storage.selftest) {
        osd_object_set_pos(is_fhd, g_osd_hdzero.osd_tempe[is_fhd][0], &g_setting.osd.element[OSD_GOGGLE_TEMP_TOP].position);

#if defined(HDZGOGGLE) || defined(HDZGOGGLE2)
        osd_object_set_pos(is_fhd, g_osd_hdzero.osd_tempe[is_fhd][1], &g_setting.osd.element[OSD_GOGGLE_TEMP_LEFT].position);
        osd_object_set_pos(is_fhd, g_osd_hdzero.osd_tempe[is_fhd][2], &g_setting.osd.element[OSD_GOGGLE_TEMP_RIGHT].position);
#elif defined(HDZBOXPRO)

#endif
    }
}

// AIRYFIRM V0.6.1: layer position of FC OSD cell (0, 0), per layer.
static int fc_grid_off_x[2], fc_grid_off_y[2];

void osd_fc_grid_snapshot(uint8_t fhd, uint16_t *cells, int *rows, int *cols,
                          int *cell_w, int *cell_h, int *off_x, int *off_y) {
    fhd &= 1;
    if (cells) {
        for (int i = 0; i < HD_VMAX; i++) {
            for (int j = 0; j < HD_HMAX; j++) {
                uint16_t ch = fc_osd[i][j];
                if (ch == 0x20)
                    ch = elrs_osd[i][j];
                cells[i * HD_HMAX + j] = ch;
            }
        }
    }
    if (rows)
        *rows = HD_VMAX;
    if (cols)
        *cols = HD_HMAX;
    if (cell_w)
        *cell_w = fhd ? OSD_WIDTH_FHD : OSD_WIDTH_HD;
    if (cell_h)
        *cell_h = fhd ? OSD_HEIGHT_FHD : OSD_HEIGHT_HD;
    if (off_x)
        *off_x = fc_grid_off_x[fhd];
    if (off_y)
        *off_y = fc_grid_off_y[fhd];
}

static void fc_osd_init(uint8_t fhd, uint16_t OFFSET_X, uint16_t OFFSET_Y) {
    uint8_t osd_width = fhd ? OSD_WIDTH_FHD : OSD_WIDTH_HD;
    uint8_t osd_height = fhd ? OSD_HEIGHT_FHD : OSD_HEIGHT_HD;

    fc_grid_off_x[fhd & 1] = OFFSET_X;
    fc_grid_off_y[fhd & 1] = OFFSET_Y;

    load_fc_osd_font(fhd);

    for (int i = 0; i < HD_VMAX; i++) {
        for (int j = 0; j < HD_HMAX; j++) {
            pthread_mutex_lock(&lvgl_mutex);
            img_arr[fhd][i][j] = lv_img_create(scr_osd[fhd]);
            lv_obj_set_size(img_arr[fhd][i][j], osd_width, osd_height);
            lv_obj_set_pos(img_arr[fhd][i][j], j * osd_width + OFFSET_X, i * osd_height + OFFSET_Y);
            pthread_mutex_unlock(&lvgl_mutex);
        }
    }

#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    if (!fhd) {
        osd_analog_rssi_create();
    }
#endif
}

static void create_osd_scr(void) {
    scr_main = lv_scr_act();
    for (uint8_t i = 0; i < 2; i++) {
        scr_osd[i] = lv_obj_create(scr_main);
        lv_obj_clear_flag(scr_main, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(scr_osd[i], LV_OBJ_FLAG_SCROLLABLE);
        if (i)
            lv_obj_set_size(scr_osd[i], DRAW_HOR_RES_FHD, DRAW_VER_RES_FHD);
        else
            lv_obj_set_size(scr_osd[i], DRAW_HOR_RES_HD, DRAW_VER_RES_HD);
        lv_obj_add_flag(scr_osd[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_style(scr_osd[i], &style_osd, 0);
    }
}

int osd_init(void) {
    const uint16_t OFFSET_X = 20;
    const uint16_t OFFSET_Y = 40;

    is_fhd = 0;

    // Update clock
    rtc_get_clock_osd_str(clock_date, sizeof(clock_date),
                          clock_time, sizeof(clock_time),
                          clock_format, sizeof(clock_format));

    create_osd_scr();

    fc_osd_init(0, OFFSET_X, OFFSET_Y);
    embedded_osd_init(0);

#if defined(HDZGOGGLE) || defined(HDZGOGGLE2)
    fc_osd_init(1, OFFSET_X + (OFFSET_X >> 1), OFFSET_Y + (OFFSET_Y >> 1));
#elif defined(HDZBOXPRO)
    fc_osd_init(1, OFFSET_X, OFFSET_Y);
#endif

    embedded_osd_init(1);

    // AIRYFIRM Live Diagnostics: one read-only label per OSD layer.
    airy_diag_overlay_init(scr_osd[0], DISP_HOR_RES_HD, DISP_VER_RES_HD,
                           scr_osd[1], DISP_HOR_RES_FHD, DISP_VER_RES_FHD);

    sem_init(&osd_semaphore, 0, 1);

    return 0;
}

void osd_fhd(uint8_t fhd) {
    is_fhd = fhd;
}

///////////////////////////////////////////////////////////////////////////////
// load_osd_file
// load_fc_osd_font
int load_fc_osd_font_bmp(const char *file, uint8_t fhd) {
    char *buf;
    struct stat stFile;
    int fd, size;
    int boundry_width;
    int osd_width = fhd ? OSD_WIDTH_FHD : OSD_WIDTH_HD;
    int osd_height = fhd ? OSD_HEIGHT_FHD : OSD_HEIGHT_HD;
    int line_size;

    LOGI("load_fc_osd_font_bmp: %s...", file);
    fd = open(file, O_RDONLY);
    if (fd < 0)
        return -1;

    if (fstat(fd, &stFile) < 0 || stFile.st_size < (off_t)sizeof(bmpFileHead) || stFile.st_size > INT_MAX) {
        close(fd);
        return -3;
    }
    size = stFile.st_size;
    buf = (char *)malloc(size);
    if (!buf) {
        close(fd);
        return -2;
    }

    size_t loaded = 0;
    while (loaded < (size_t)size) {
        ssize_t rd = read(fd, buf + loaded, (size_t)size - loaded);
        if (rd <= 0) {
            close(fd);
            free(buf);
            return -3;
        }
        loaded += (size_t)rd;
    }

    close(fd);

    bmpFileHead *bmp = (bmpFileHead *)buf;
    // Check before adding: biClrUsed can wrap size_t on 32-bit targets.
    if ((size_t)bmp->info.biClrUsed > (size_t)size - sizeof(bmpFileHead)) {
        free(buf);
        return -3;
    }
    size_t pixel_offset = sizeof(bmpFileHead) + (size_t)bmp->info.biClrUsed;

    // Reject incomplete or incompatible atlases before changing any live glyphs.
    if (bmp->file.bfType != 0x4d42 || bmp->info.biBitCount != 24 ||
        bmp->info.biCompression != 0 || bmp->file.bfOffBits != pixel_offset ||
        pixel_offset > (size_t)size) {
        free(buf);
        return -3;
    }
    char *pb = buf + pixel_offset;

    if (bmp->info.biWidth == (OSD_HNUM * osd_width)) {
        // no boundry
        boundry_width = OSD_BOUNDRY_0;
    } else {
        // have boundry
        boundry_width = OSD_BOUNDRY_1;
    }

    line_size = (((osd_width + boundry_width) * OSD_HNUM + boundry_width) * 3 + 3) & 0xFFFC; // 4bytes align
    if (bmp->info.biWidth != (uint32_t)((osd_width + boundry_width) * OSD_HNUM + boundry_width) ||
        bmp->info.biHeight != (uint32_t)((osd_height + boundry_width) * OSD_VNUM + boundry_width) ||
        (size_t)bmp->info.biHeight > ((size_t)size - pixel_offset) / (size_t)line_size) {
        free(buf);
        return -3;
    }

    // read OSD font
    uint8_t h, v;
    uint8_t x, y;
    uint32_t addr;
    uint8_t offset;

    for (v = 0; v < OSD_VNUM; v++) {
        for (h = 0; h < OSD_HNUM; h++) {
            // calc vertical and horizontal black boundry.
            addr = (v + 1) * boundry_width * line_size + (h + 1) * boundry_width * 3;
            // calc size that have read.
            addr += v * osd_height * line_size;
            addr += h * osd_width * 3;

            for (y = 0; y < osd_height; y++) {
                for (x = 0; x < osd_width; x++) {
                    if (fhd)
                        osdFont_fhd[OSD_VNUM - v - 1][h][osd_height - y - 1][x] = (0xffu << 24) + ((pb[addr + x * 3] & 0xff)) + ((pb[addr + x * 3 + 1] & 0xff) << 8) + ((pb[addr + x * 3 + 2] & 0xff) << 16);
                    else
                        osdFont_hd[OSD_VNUM - v - 1][h][osd_height - y - 1][x] = (0xffu << 24) + ((pb[addr + x * 3] & 0xff)) + ((pb[addr + x * 3 + 1] & 0xff) << 8) + ((pb[addr + x * 3 + 2] & 0xff) << 16);
                }
                addr += line_size;
            }
        }
    }

    if (fhd) {
        for (v = 0; v < OSD_VNUM; v++) {
            for (h = 0; h < OSD_HNUM; h++) {
                int index = v * OSD_HNUM + h;
                osd_font_fhd.data[index].header.cf = LV_IMG_CF_TRUE_COLOR;
                osd_font_fhd.data[index].header.always_zero = 0;
                osd_font_fhd.data[index].header.reserved = 0;
                osd_font_fhd.data[index].header.w = osd_width;
                osd_font_fhd.data[index].header.h = osd_height;
                osd_font_fhd.data[index].data_size = osd_width * osd_height * LV_COLOR_SIZE / 8;
                osd_font_fhd.data[index].data = (uint8_t *)&osdFont_fhd[v][h][0][0];
            }
        }
    } else {
        for (v = 0; v < OSD_VNUM; v++) {
            for (h = 0; h < OSD_HNUM; h++) {
                int index = v * OSD_HNUM + h;
                osd_font_hd.data[index].header.cf = LV_IMG_CF_TRUE_COLOR;
                osd_font_hd.data[index].header.always_zero = 0;
                osd_font_hd.data[index].header.reserved = 0;
                osd_font_hd.data[index].header.w = osd_width;
                osd_font_hd.data[index].header.h = osd_height;
                osd_font_hd.data[index].data_size = osd_width * osd_height * LV_COLOR_SIZE / 8;
                osd_font_hd.data[index].data = (uint8_t *)&osdFont_hd[v][h][0][0];
            }
        }
    }
    // The BMP pixels have been copied into osdFont_hd/osdFont_fhd. LVGL's
    // image descriptors refer to those static arrays, not to this file buffer.
    free(buf);
    return 0;
}

void load_fc_osd_font(uint8_t fhd) {
    char fp[3][256];
    int i;

    if (fhd) {
        snprintf(fp[0], sizeof(fp[0]), "%s/resource/OSD/FC/%s_FHD_000.bmp", path_extsd(), fc_variant);
        snprintf(fp[1], sizeof(fp[1]), "%s/resource/OSD/FC/%s_FHD_000.bmp", path_app(), fc_variant);
        snprintf(fp[2], sizeof(fp[2]), "%s/resource/OSD/FC/BTFL_FHD_000.bmp", path_app());
    } else {
        snprintf(fp[0], sizeof(fp[0]), "%s/resource/OSD/FC/%s_000.bmp", path_extsd(), fc_variant);
        snprintf(fp[1], sizeof(fp[1]), "%s/resource/OSD/FC/%s_000.bmp", path_app(), fc_variant);
        snprintf(fp[2], sizeof(fp[2]), "%s/resource/OSD/FC/BTFL_000.bmp", path_app());
    }

    // Optimized for runtime execution
    if (0 == strncmp(fc_variant, "ARDU", sizeof(fc_variant))) {
        g_fc_variant_type = FC_VARIANT_ARDU;
    } else if (0 == strncmp(fc_variant, "BTFL", sizeof(fc_variant))) {
        g_fc_variant_type = FC_VARIANT_BTFL;
    } else if (0 == strncmp(fc_variant, "EMUF", sizeof(fc_variant))) {
        g_fc_variant_type = FC_VARIANT_EMUF;
    } else if (0 == strncmp(fc_variant, "INAV", sizeof(fc_variant))) {
        g_fc_variant_type = FC_VARIANT_INAV;
    } else if (0 == strncmp(fc_variant, "QUIC", sizeof(fc_variant))) {
        g_fc_variant_type = FC_VARIANT_QUIC;
    } else {
        g_fc_variant_type = FC_VARIANT_UNKNOWN;
    }

    // Bind Clock format to time OSD offsets
    switch (g_fc_variant_type) {
    case FC_VARIANT_ARDU:
    case FC_VARIANT_BTFL:
    case FC_VARIANT_EMUF:
    case FC_VARIANT_INAV:
        clock_format_offsets[OSD_RESOURCE_720] = 150;
        clock_format_offsets[OSD_RESOURCE_1080] = 100;
        break;
    case FC_VARIANT_QUIC:
        clock_format_offsets[OSD_RESOURCE_720] = 140;
        clock_format_offsets[OSD_RESOURCE_1080] = 90;
        break;
    default:
        clock_format_offsets[OSD_RESOURCE_720] = 124;
        clock_format_offsets[OSD_RESOURCE_1080] = 74;
        break;
    }

    for (i = 0; i < 3; i++) {
        if (!load_fc_osd_font_bmp(fp[i], fhd)) {
            LOGI(" succecss!");
            return;
        } else
            LOGE(" failed!");
    }
}

void osd_shadow_clear(void) {
    for (int i = 0; i < HD_VMAX; i++) {
        for (int j = 0; j < HD_HMAX; j++) {
            if (osd_buf_shadow[i][j] != 0x20) {
                osd_buf_shadow[i][j] = 0x20;
                draw_osd_on_screen(i, j);
            }
        }
    }
}

///////////////////////////////////////////////////////////////////////////////
// Threads for updating FC OSD

void osd_signal_update() {
    sem_post(&osd_semaphore);
}

#ifdef EMULATOR_BUILD
// Mock a Betaflight MSP-DisplayPort OSD so the emulator's FPV view is
// representative for design work — no flight controller required.
// Edit the PUT(row, col, "text") lines to try layouts, rebuild, and see it render.
// Grid is HD_VMAX(18) rows x HD_HMAX(50) cols; (0,0) is top-left.
/* AIRYFIRM V4 stability (EMULATOR ONLY):
 *   AIRY_CANOPY_EMU_FC_DYNAMIC  the mock FC's values move like a flight's,
 *                               re-sent several times a second
 *   AIRY_CANOPY_EMU_CHAOS       also cycles every 4 s through: normal, FC
 *                               silent (stale grid), INAV variant, garbage
 *                               cells, blank grid, warnings, video lost,
 *                               Betaflight's stick menu (CMS).
 *   AIRY_CANOPY_EMU_FC_MENU     Betaflight's stick menu stays open.
 *   AIRY_CANOPY_EMU_FC_STATS    its post-flight statistics stay open.
 *   AIRY_CANOPY_EMU_CONTROL     a file read on every injection, to change the
 *                               scene of a running emulator: "warn=TEXT", "warnlow=TEXT",
 *                               "top", "whoop" (1S, no GPS), "bare" (only the
 *                               mode and the VTX), "menu", "stats", "dead" (the VTX repeats the
 *                               last rows), "silent", "unlocked",
 *                               "source=N" (source_t), "profile=N",
 *                               "view=0|1", "nosignal", "dlq=0..8", "ratio43=0|1", "cam43=0|1",
 *                               "corner=0..3" with "detail=0..2" (Diagnostics),
 *                               "mode=HEX" (camTypeDetect).
 *                               What thread_osd has drawn and where the wings
 *                               are is written to FILE.out. */
static bool emu_mock_silent;
static int emu_chaos_phase(void) {
    if (!getenv("AIRY_CANOPY_EMU_CHAOS")) return 0;
    return (int)((time(NULL) / 4) % 9);
}

#include "emulator/dm5680_emu.h"
static char emu_ctl[512];
static bool emu_ctl_read(void) {
    const char *path = getenv("AIRY_CANOPY_EMU_CONTROL");
    if (!path) return false;
    FILE *f = fopen(path, "r");
    const size_t n = f ? fread(emu_ctl + 1, 1, sizeof(emu_ctl) - 2, f) : 0;
    if (f) fclose(f);
    emu_ctl[0] = '\n';
    emu_ctl[n + 1] = 0;
    return true;
}
/* The rest of the line that starts with key (NULL: no such line). */
static const char *emu_ctl_get(const char *key) {
    static char out[4][64];
    static int slot;
    char k[32];
    snprintf(k, sizeof(k), "\n%s", key);
    const char *p = strstr(emu_ctl, k);
    if (!p) return NULL;
    p += strlen(k);
    char *o = out[slot++ & 3];
    size_t i = 0;
    while (p[i] && p[i] != '\n' && i < 63) { o[i] = p[i]; i++; }
    o[i] = 0;
    return o;
}
static void emu_ctl_apply(void) {
    const char *v;
    if ((v = emu_ctl_get("source="))) g_source_info.source = (source_t)atoi(v);
    if ((v = emu_ctl_get("view="))) g_setting.airy.canopy = atoi(v) != 0;
    if ((v = emu_ctl_get("profile="))) g_setting.airy.profile = airy_profile_from_long(atoi(v));
    airy_emu_no_signal = emu_ctl_get("nosignal") != NULL;
    if ((v = emu_ctl_get("dlq="))) airy_emu_dlq = (uint8_t)atoi(v);
    if ((v = emu_ctl_get("ratio43="))) g_setting.airy.canopy_43 = atoi(v) != 0;
    static int corner = -1, level = -1;
    const char *c = emu_ctl_get("corner="), *d = emu_ctl_get("detail=");
    if (c && d && (atoi(c) != corner || atoi(d) != level)) {
        g_setting.airy.diag_pos = airy_diag_pos_from_long(corner = atoi(c));
        g_setting.airy.diag_level = airy_diag_level_from_long(level = atoi(d));
        airy_diag_overlay_invalidate();
    }
    /* What is on screen: the cells thread_osd drew last, and the wings. */
    char path[256], tmp[264];
    snprintf(path, sizeof(path), "%s.out", getenv("AIRY_CANOPY_EMU_CONTROL"));
    snprintf(tmp, sizeof(tmp), "%s.t", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "masked=%d source=%d osd_mode=%d\n", osd_fc_hidden(), g_source_info.source, g_setting.osd.embedded_mode);
    for (int side = 0; side < 2; side++) {
        int x = 0, y = 0, w = 0, h = 0;
        const uint32_t *px;
        const bool on = airy_canopy_view_wing(is_fhd, side == 0, &x, &y, &w, &h, &px);
        fprintf(f, "wing%d=%d x=%d y=%d w=%d h=%d\n", side, on, x, y, w, h);
    }
    extern char airy_canopy_emu_words[2][256];
    fprintf(f, "left %s\nright %s\n", airy_canopy_emu_words[0], airy_canopy_emu_words[1]);
    for (int i = 0; i < HD_VMAX; i++) {
        fprintf(f, "%02d|", i);
        for (int j = 0; j < HD_HMAX; j++) {
            const uint16_t c = osd_buf_shadow[i][j];
            fputc(c == 0x20 || c == 0 ? ' ' : c > 0x20 && c < 0x60 ? (int)c : '#', f);
        }
        fputs("|\n", f);
    }
    fclose(f);
    rename(tmp, path);
}

void osd_inject_mock_fc(void) {
    /* A Betaflight 4.5.3 screen as its OSD elements draw it
     * (src/main/osd/osd_elements.c, symbols from drivers/osd_symbols.h), so
     * the emulator exercises the same glyphs the goggle receives from a real
     * flight controller. SYNTHETIC values. */
    static unsigned n;
    n++;
    const bool dynamic = getenv("AIRY_CANOPY_EMU_FC_DYNAMIC") || getenv("AIRY_CANOPY_EMU_CHAOS");
    const int phase = emu_chaos_phase();
    const bool ctl = emu_ctl_read();
    if (ctl) emu_ctl_apply();
    emu_mock_silent = phase == 2 || (ctl && emu_ctl_get("silent"));
    if (ctl) g_latency_locked = !emu_ctl_get("unlocked");
    if (phase == 7) {
        g_latency_locked = false;
        rx_status[0].rx_rssi[0] = rx_status[0].rx_rssi[1] = 0xF0;
        rx_status[1].rx_rssi[0] = rx_status[1].rx_rssi[1] = 0xE0;
    } else if (dynamic) {
        if (!ctl) g_latency_locked = true;
        for (int i = 0; i < 2; i++)
            for (int k = 0; k < 2; k++) rx_status[i].rx_rssi[k] = (uint8_t)(0x10 + (n * (7 + i + k)) % 0x90);
    }
    if (emu_mock_silent) return;   /* the FC goes quiet: the grid turns stale */
    if (ctl && emu_ctl_get("dead")) {  /* the VTX repeats a dead FC's last rows */
        fc_osd_touch();
        osd_signal_update();
        return;
    }
    for (int i = 0; i < HD_VMAX; i++)
        for (int j = 0; j < HD_HMAX; j++)
            fc_osd[i][j] = phase == 4 ? (uint16_t)(rand() & 0x1FF) : 0x20;
#define PUT(r, c, s)                                                    \
    do {                                                                \
        const char *_p = (s);                                           \
        for (int _k = 0; _p[_k] && ((c) + _k) < HD_HMAX; _k++)          \
            fc_osd[(r)][(c) + _k] = (uint16_t)(uint8_t)_p[_k];          \
    } while (0)
    char b[32];
    const float sag = dynamic ? (float)(n % 37) * 0.004f : 0;
    const float cell = dynamic ? 4.20f - (float)(n % 3000) * 0.0003f - sag : 3.92f;
    const float amps = dynamic ? 2.0f + (float)((n * 13) % 780) / 10.0f : 12.4f;
    static uint32_t armed_ms, armed_last;
    const bool grounded = ctl && emu_ctl_get("grounded");   /* on the bench: the armed timer stands still */
    if (!grounded) armed_ms += lv_tick_elaps(armed_last);
    armed_last = lv_tick_get();
    const int fly = dynamic ? (int)(armed_ms / 1000) % 6000 : 323;
    const int speed = dynamic ? (int)((n * 3) % 141) : 58;
    const int lq = dynamic ? 60 + (int)(n % 40) : 99;
    const int dist = dynamic ? (int)((n * 11) % 2500) : 120;
    /* Betaflight's CMS (cms.c): the screen cleared, its pages text only. */
    const bool menu = phase == 8 || getenv("AIRY_CANOPY_EMU_FC_MENU") || (ctl && emu_ctl_get("menu"));
    if (getenv("AIRY_CANOPY_EMU_FC_STATS") || (ctl && emu_ctl_get("stats"))) {
        PUT(4, 18, "--- STATS ---");
        PUT(6, 12, "MIN BATTERY       : 14.80" "\x06");
        PUT(7, 12, "MAX SPEED         : 112");
        PUT(8, 12, "USED MAH          : 1250" "\x07");
    } else if (menu) {
        PUT(3, 20, "-- MAIN --");
        PUT(5, 19, ">PROFILE");
        PUT(6, 20, "FEATURES");
        PUT(7, 20, "OSD");
        PUT(8, 20, "FC&FIRMWARE");
        PUT(9, 20, "MISC");
        PUT(10, 20, "SAVE/EXIT");
    } else if (phase != 5) {
        // ---- top row: pack voltage / timer / link ----
        const bool bare = ctl && emu_ctl_get("bare"), whoop = bare || (ctl && emu_ctl_get("whoop"));
        if (!bare) {
        snprintf(b, sizeof(b), whoop ? "\x92%.2f\x06" : "\x92%.1f\x06", whoop ? cell : cell * 4); PUT(0, 1, b);   // SYM_BATT_4 main battery SYM_VOLT
        snprintf(b, sizeof(b), "\x9c%02d:%02d", fly / 60, fly % 60); PUT(0, 22, b);   // SYM_FLY_M timer
        PUT(0, 44, "\x01" "98");            // SYM_RSSI
        snprintf(b, sizeof(b), "\x92%.2f\x06", cell); PUT(1, 1, b);       // average cell voltage
        snprintf(b, sizeof(b), "\x7b" "2:%2d", lq > 99 ? 99 : lq); PUT(1, 44, b);   // CRSF rf mode : LQ
        snprintf(b, sizeof(b), "%3d.%02d\x9a", (int)amps, (int)(amps * 100) % 100); PUT(2, 1, b);  // current SYM_AMP
        }
        // ---- middle: altitude / crosshair / speed ----
        if (!whoop) PUT(8, 1, "\x7f" "42.0" "\x0c");   // SYM_ALTITUDE ... SYM_M
        PUT(8, 24, "-+-");
        snprintf(b, sizeof(b), "\x70%3d\x9e", speed); if (!whoop) PUT(8, 44, b);      // SYM_SPEED ... SYM_KPH
        // ---- bottom: throttle / mode / capacity / gps / disarmed ----
        // AIRY_CANOPY_EMU_FC_TOP: a pilot who keeps the bottom corners free for
        // the Canopy wings (everything moved to the top rows).
        const bool top = getenv("AIRY_CANOPY_EMU_FC_TOP") || (ctl && emu_ctl_get("top"));
        PUT(top ? 2 : 16, top ? 44 : 1, "\x04" " 42");           // SYM_THR
        PUT(top ? 4 : 16, 23, dynamic && (n / 40) % 2 ? "ANGL" : "ACRO");
        snprintf(b, sizeof(b), "%4d\x07", whoop ? fly * 3 / 2 % 450 : 1250);
        if (!bare) PUT(top ? 3 : 16, top ? 44 : 42, b);         // SYM_MAH
        if (!whoop) PUT(top ? 3 : 17, 1, "\x1e\x1f" "12");      // SYM_SAT_L SYM_SAT_R
        if (grounded || (!dynamic || (n / 60) % 2)) PUT(12, 21, "DISARMED");
        if (ctl && emu_ctl_get("craft=")) PUT(6, 18, emu_ctl_get("craft="));   // OSD_CRAFT_NAME
        PUT(top ? 4 : 17, top ? 1 : 42, "R:1:25");               // OSD_VTX_CHANNEL band:chan:power
        snprintf(b, sizeof(b), "\x11%d\x0c", dist); if (!whoop) PUT(top ? 5 : 15, top ? 44 : 1, b);   // SYM_HOMEFLAG ... SYM_M
        // AIRY_CANOPY_EMU_FC_WARN: a Betaflight warning text where osd_warnings.c
        // draws it (e.g. "FAIL SAFE", "RSSI LOW").
        const char *warn = ctl ? emu_ctl_get("warn=") : getenv("AIRY_CANOPY_EMU_FC_WARN");
        if (warn && *warn) PUT(10, 20, warn);
        if (ctl && emu_ctl_get("warnlow=")) PUT(14, 10, emu_ctl_get("warnlow="));   // under the left wing
        if (phase == 6) { PUT(10, 20, "FAIL SAFE"); PUT(11, 20, " LAND NOW"); }
    }
#undef PUT
    /* The VTX configuration packet the goggle would receive with it:
     * 540p90, FC variant BTFL (INAV in chaos phase 3), msp_displayport.c
     * parser_config layout; VTX temperature level 4. */
    uint8_t config[13] = {12, 0xEE, 'B', 'T', 'F', 'L', 0, 0x84, 0, 0, 0, 0, 0x55};
    if (phase == 3) memcpy(config + 2, "INAV", 4);
    if (ctl) {
        const char *v = emu_ctl_get("cam43=");
        if (v && atoi(v)) config[12] = 0xAA;
        if ((v = emu_ctl_get("mode="))) config[1] = (uint8_t)strtol(v, NULL, 16);   // camTypeDetect: EE 540p90, 99 720p60
    }
    static uint8_t lq_counter;
    config[6] = lq_counter++;
    parser_config(config);
    fc_osd_touch();
    osd_signal_update();
}

void osd_emu_mock_stream(void) {
    if (emu_mock_silent) return;
    g_osd_update_cnt = 0;
    fc_osd_touch();
}
#endif

/* Written by the main loop (which holds lvgl_mutex), read by thread_osd: its
 * own lock, held only to copy, and never while taking lvgl_mutex. */
static pthread_mutex_t fc_mask_lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
    bool on;
    uint64_t at;
    uint8_t hide[HD_VMAX][HD_HMAX];
    uint16_t built_for[HD_VMAX][HD_HMAX];
} fc_mask;

bool osd_fc_hidden(void) {
    pthread_mutex_lock(&fc_mask_lock);
    const bool on = fc_mask.on;
    pthread_mutex_unlock(&fc_mask_lock);
    return on;
}

bool osd_fc_set_mask(const uint8_t *hide, const uint16_t *built_for) {
    const bool on = hide && built_for;
    pthread_mutex_lock(&fc_mask_lock);
    const bool flipped = fc_mask.on != on;
    bool changed = flipped;
    if (on) {
        changed |= memcmp(fc_mask.hide, hide, sizeof(fc_mask.hide)) ||
                   memcmp(fc_mask.built_for, built_for, sizeof(fc_mask.built_for));
        memcpy(fc_mask.hide, hide, sizeof(fc_mask.hide));
        memcpy(fc_mask.built_for, built_for, sizeof(fc_mask.built_for));
        fc_mask.at = airy_mono_ms();
    }
    fc_mask.on = on;
    pthread_mutex_unlock(&fc_mask_lock);
    if (flipped)
        LOGI("AIRY Canopy: Betaflight OSD %s", on ? "hidden (telemetry only, messages stay)" : "shown");
    if (changed)
        osd_signal_update(); // redraw through thread_osd
    return flipped;
}

/* The grid as it is drawn: fc_osd less what the mask blanks. */
static void fc_visible_cells(uint16_t out[HD_VMAX][HD_HMAX]) {
    pthread_mutex_lock(&fc_mask_lock);
    const bool on = fc_mask.on && airy_mono_ms() - fc_mask.at <= OSD_FC_MASK_TTL_MS;
    for (int i = 0; i < HD_VMAX; i++)
        for (int j = 0; j < HD_HMAX; j++) {
            const uint16_t ch = fc_osd[i][j];
            out[i][j] = on && airy_fc_cell_hidden(fc_mask.hide[i][j], fc_mask.built_for[i][j], ch) ? 0x20 : ch;
        }
    pthread_mutex_unlock(&fc_mask_lock);
}

void *thread_osd(void *ptr) {
    static uint8_t fhd_d = 0;
    for (;;) {
        // wait for signal to render
        sem_wait(&osd_semaphore);

        // clear shadow buffer when mode changes
        if (fhd_d != is_fhd) {
            osd_shadow_clear();
            fhd_d = is_fhd;
        }

        // display osd
        static uint16_t visible[HD_VMAX][HD_HMAX];
        fc_visible_cells(visible);
        for (int i = 0; i < HD_VMAX; i++) {
            for (int j = 0; j < HD_HMAX; j++) {
                uint16_t ch = visible[i][j];
                if (ch == 0x20)
                    ch = elrs_osd[i][j];
                if (ch != osd_buf_shadow[i][j]) {
                    osd_buf_shadow[i][j] = ch;
                    draw_osd_on_screen(i, j);
                }
            }
        }
    }
    return NULL;
}
