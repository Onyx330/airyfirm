#include "core/airy_diag_overlay.h"

#include <stdio.h>
#include <string.h>

#include "core/airy_diag.h"
#include "core/battery.h"
#include "core/dvr.h"
#include "core/msp_displayport.h"
#include "core/osd.h"
#include "core/settings.h"
#include "driver/dm5680.h"
#include "driver/fans.h"
#include "driver/nct75.h"
#include "driver/rtc6715.h"
#include "ui/airy_theme.h"
#include "ui/page_common.h"
#include "util/sdcard.h"

_Static_assert(NCT_TEMP_READ_ERROR == AIRY_DIAG_SENSOR_READ_ERROR,
               "airy_diag must recognise the NCT75 read-error result");

typedef struct {
    lv_obj_t *label;
    int w, h;
} diag_layer_t;

static diag_layer_t layers[2];
static uint32_t last_refresh_ms;
static uint32_t sample_count;
static bool dirty = true;
static uint32_t applied_accent = 0xFFFFFFFFu;

static void style_label(lv_obj_t *label, bool fhd) {
    lv_obj_set_style_text_font(label, fhd ? &lv_font_montserrat_24 : &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_obj_set_style_bg_color(label, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_50, 0);
    lv_obj_set_style_pad_all(label, fhd ? 9 : 6, 0);
    lv_obj_set_style_border_side(label, LV_BORDER_SIDE_LEFT, 0);
    lv_obj_set_style_border_width(label, 3, 0);
    lv_obj_set_style_radius(label, 0, 0);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
}

void airy_diag_overlay_init(lv_obj_t *layer_hd, int hd_w, int hd_h,
                            lv_obj_t *layer_fhd, int fhd_w, int fhd_h) {
    lv_obj_t *parents[2] = {layer_hd, layer_fhd};
    int ws[2] = {hd_w, fhd_w}, hs[2] = {hd_h, fhd_h};
    for (int i = 0; i < 2; i++) {
        layers[i].w = ws[i];
        layers[i].h = hs[i];
        layers[i].label = parents[i] ? lv_label_create(parents[i]) : NULL;
        if (layers[i].label) {
            lv_label_set_text(layers[i].label, "");
            style_label(layers[i].label, i == 1);
        }
    }
    dirty = true;
}

void airy_diag_overlay_hide(void) {
    for (int i = 0; i < 2; i++)
        if (layers[i].label && !lv_obj_has_flag(layers[i].label, LV_OBJ_FLAG_HIDDEN))
            lv_obj_add_flag(layers[i].label, LV_OBJ_FLAG_HIDDEN);
}

void airy_diag_overlay_invalidate(void) {
    dirty = true;
    last_refresh_ms = 0;
}

uint32_t airy_diag_overlay_sample_count(void) {
    return sample_count;
}

/* Cached globals only: nothing here talks to I2C, UART or the filesystem. */
static void take_snapshot(airy_diag_snapshot_t *s) {
    airy_diag_snapshot_init(s);
    switch (g_source_info.source) {
    case SOURCE_HDZERO: s->source = AIRY_SRC_HDZERO; break;
    case SOURCE_AV_MODULE: s->source = AIRY_SRC_ANALOG; break;
    case SOURCE_AV_IN: s->source = AIRY_SRC_AV_IN; break;
    case SOURCE_HDMI_IN: s->source = AIRY_SRC_HDMI_IN; break;
    default: s->source = AIRY_SRC_OTHER; break;
    }
    if (s->source == AIRY_SRC_HDZERO) {
        s->rx_valid[0] = rx_status[0].rx_valid;
        s->rx_valid[1] = rx_status[1].rx_valid;
        /* Same antenna order as the native ant0..ant3 OSD icons. */
        s->rx_rssi[0] = rx_status[0].rx_rssi[1];
        s->rx_rssi[1] = rx_status[0].rx_rssi[0];
        s->rx_rssi[2] = rx_status[1].rx_rssi[1];
        s->rx_rssi[3] = rx_status[1].rx_rssi[0];
        s->rx_stat = rx_status[0].rx_Stat;
        s->vlq = link_quality <= 8 ? link_quality : -1;
        s->llock = g_latency_locked;
        s->vtx_temp_raw = vtxTempInfo;
        snprintf(s->channel, sizeof(s->channel), "%s",
                 channel2str(1, g_setting.source.hdzero_band, g_setting.scan.channel & 0x7F));
        s->bw_narrow = hdzero_effective_bw() ? 1 : 0;
        const camera_video_t cam = camera_video_snapshot();
        s->cam_mode = cam.mode;
        s->cam_43 = cam.is_43;
        s->cam_reported = camera_video_is_reported();
    }
#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    else if (s->source == AIRY_SRC_ANALOG) {
        /* Only the built-in receiver's RSSI and channel are known. */
        if (g_setting.source.analog_module == SETTING_SOURCES_ANALOG_MODULE_INTERNAL ||
            g_setting.source.auto_protocol_detect) {
            s->analog_rssi_mv = rtc6715.rssi;
            snprintf(s->channel, sizeof(s->channel), "%s",
                     channel2str(0, g_setting.source.hdzero_band, g_setting.source.analog_channel & 0x7F));
        }
    }
#endif
    s->goggle_temp_decic = airy_diag_goggle_temp(g_temperature.top);
    s->overheat = g_temperature.is_overheat;
    s->fan_level = fan_speed.top;
    s->input_mv = battery_get_millivolts(false);
    s->sd_ready = g_sdcard_enable && g_sdcard_ready;
    s->rec_active = dvr_is_recording;
    s->rec_ts = g_setting.record.format_ts;
    s->bitrate_scale = g_setting.record.bitrate_scale;
    s->sd_free_mb = s->sd_ready ? sdcard_free_size() : -1;
    sample_count++;
}

void airy_diag_overlay_update(uint8_t is_fhd, bool osd_visible) {
    const bool enabled = g_setting.airy.diag_enabled && osd_visible;
    if (!enabled) {
        airy_diag_overlay_hide();
        last_refresh_ms = 0;
        return;
    }
    if (!airy_diag_due(true, lv_tick_get(), &last_refresh_ms) && !dirty)
        return;
    dirty = false;

    diag_layer_t *layer = &layers[is_fhd ? 1 : 0];
    diag_layer_t *other = &layers[is_fhd ? 0 : 1];
    if (!layer->label)
        return;
    if (other->label && !lv_obj_has_flag(other->label, LV_OBJ_FLAG_HIDDEN))
        lv_obj_add_flag(other->label, LV_OBJ_FLAG_HIDDEN);

    airy_diag_snapshot_t snap;
    take_snapshot(&snap);
    char text[512];
    airy_diag_format(&snap, g_setting.airy.diag_level, text, sizeof(text));

    /* Only touch LVGL when the text actually changed. */
    if (strcmp(lv_label_get_text(layer->label), text) != 0)
        lv_label_set_text(layer->label, text);

    uint32_t accent = airy_theme_hex(AIRY_ROLE_ACCENT);
    if (accent != applied_accent) {
        for (int i = 0; i < 2; i++)
            if (layers[i].label)
                lv_obj_set_style_border_color(layers[i].label, lv_color_hex(accent), 0);
        applied_accent = accent;
    }

    lv_obj_update_layout(layer->label);
    int x, y;
    airy_diag_origin(g_setting.airy.diag_pos, layer->w, layer->h,
                     g_setting.osd.embedded_mode == EMBEDDED_4x3,
                     lv_obj_get_width(layer->label), lv_obj_get_height(layer->label), &x, &y);
    lv_obj_set_pos(layer->label, x, y);
    if (lv_obj_has_flag(layer->label, LV_OBJ_FLAG_HIDDEN))
        lv_obj_clear_flag(layer->label, LV_OBJ_FLAG_HIDDEN);
}
