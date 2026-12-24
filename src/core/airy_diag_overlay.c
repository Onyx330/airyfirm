#include "core/airy_diag_overlay.h"

/* Canopy geometry below follows gehee/kestrel-gnd hud/hud_canopy.cpp and
 * ui/canopy.hpp (GPL-3.0). The original Diagnostics code is retained.
 * See docs/licenses/kestrel-gnd-GPL-3.0.txt and the projection port notice.
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <math.h>

#include <log/log.h>

#include "core/airy_diag.h"
#include "core/airy_metrics.h"
#include "core/airy_canopy_projection.h"
#include "core/airy_canopy_bind.h"
#include "core/airy_canopy_layout.h"
#include "core/airy_fc_mask.h"
#include "core/airy_fc_osd.h"
#include "ui/airy_canopy_view.h"
#include "ui/airy_diag_studio.h"
#include "core/battery.h"
#include "core/dvr.h"
#include "core/msp_displayport.h"
#include "core/osd.h"
#include "core/settings.h"
#include "core/scan_core.h"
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
static uint32_t applied_border[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
static bool have_pos[2];
static int pos_x[2], pos_y[2];
static airy_diag_state_t placement_state = AIRY_DIAG_STATE_NORMAL;
static uint32_t fallback_count; /* placement fallbacks entered (gdb/tests) */

#define AIRY_DIAG_FALLBACK_BORDER 0xFFB000u /* amber */

static const char *state_name(airy_diag_state_t s) {
    switch (s) {
    case AIRY_DIAG_STATE_NORMAL: return "normal";
    case AIRY_DIAG_STATE_MOVED: return "moved off FC OSD";
    case AIRY_DIAG_STATE_REDUCED: return "reduced detail to fit";
    case AIRY_DIAG_STATE_YIELDED: return "hidden, FC OSD has priority";
    default: return "?";
    }
}

/* Size the label would take for text, without touching the label. */
static void measure_label(lv_obj_t *label, const char *text, int *w, int *h) {
    lv_point_t sz;
    lv_txt_get_size(&sz, text, lv_obj_get_style_text_font(label, LV_PART_MAIN),
                    lv_obj_get_style_text_letter_space(label, LV_PART_MAIN),
                    lv_obj_get_style_text_line_space(label, LV_PART_MAIN),
                    LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    *w = sz.x + lv_obj_get_style_pad_left(label, LV_PART_MAIN) +
         lv_obj_get_style_pad_right(label, LV_PART_MAIN);
    *h = sz.y + lv_obj_get_style_pad_top(label, LV_PART_MAIN) +
         lv_obj_get_style_pad_bottom(label, LV_PART_MAIN);
}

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
    airy_studio_init(layer_hd,layer_fhd);
    airy_canopy_view_init(layer_hd, hd_w, hd_h, layer_fhd, fhd_w, fhd_h);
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
    airy_studio_hide();
    airy_canopy_view_hide();
    osd_fc_set_mask(NULL, NULL);   /* Betaflight's OSD is back whenever the Canopy is off */
    for (int i = 0; i < 2; i++) {
        have_pos[i] = false;
        if (layers[i].label && !lv_obj_has_flag(layers[i].label, LV_OBJ_FLAG_HIDDEN))
            lv_obj_add_flag(layers[i].label, LV_OBJ_FLAG_HIDDEN);
    }
}

void airy_diag_overlay_invalidate(void) {
    dirty = true;
    last_refresh_ms = 0;
    /* A new corner or detail level: search again from the user's corner. */
    have_pos[0] = have_pos[1] = false;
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
    s->record_osd=g_setting.record.osd;
    s->fan_auto=g_setting.fans.auto_mode;
#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    if(s->source==AIRY_SRC_HDZERO) for(size_t i=0;i<scan_freq_table_len;i++) {
        if(scan_freq_table[i].hdz_band==g_setting.source.hdzero_band &&
           scan_freq_table[i].hdz_channel==((g_setting.scan.channel & 0x7f)-1)) {
            s->channel_mhz=scan_freq_table[i].freq_mhz; break;
        }
    }
#endif
    sample_count++;
}

/* A wing never covers the flight controller's OSD: where a non-blank FC
 * glyph cell has wing pixels under it, that wing yields (is hidden) until
 * the cell clears - the FC OSD keeps priority, and nothing it draws is moved
 * or removed. Reversible: the wing returns by itself. */
static bool canopy_yielded[2];
static uint64_t canopy_hit_at[2];   /* a blinking message must not blink the wing */
static uint32_t canopy_yield_count;
#define CANOPY_YIELD_HOLD_MS 1500

bool airy_canopy_ratio43(void) {
    const camera_video_t cam = camera_video_snapshot();
    return airy_canopy_layout_43(g_setting.airy.canopy_43,
                                 g_source_info.source == SOURCE_HDZERO && camera_video_is_reported(), cam.is_43);
}

/* hide/built_for: the cells about to be blanked (airy_fc_mask.h), or NULL. */
static void canopy_yield_to_fc(int layer, const uint8_t *hide, const uint16_t *built_for) {
    static uint16_t cells[HD_VMAX * HD_HMAX];
    airy_fc_grid_t g;
    osd_fc_grid_snapshot(layer, cells, &g.rows, &g.cols, &g.cell_w, &g.cell_h, &g.off_x, &g.off_y);
    for (int side = 0; side < 2; side++) {
        int x, y, w, h;
        const uint32_t *px;
        if (!airy_canopy_view_wing(layer, side == 0, &x, &y, &w, &h, &px)) {
            canopy_yielded[side] = false;
            canopy_hit_at[side] = 0;
            continue;
        }
        int hits = 0;
        for (int row = 0; row < g.rows && !hits; row++)
            for (int col = 0; col < g.cols && !hits; col++) {
                const uint16_t v = cells[row * g.cols + col];
                if (v == 0x00 || v == 0x20) continue;
                if (hide && airy_fc_cell_hidden(hide[row * g.cols + col], built_for[row * g.cols + col], v)) continue;
                const int cx1 = g.off_x + col * g.cell_w, cy1 = g.off_y + row * g.cell_h;
                const int ax = cx1 > x ? cx1 : x, ay = cy1 > y ? cy1 : y;
                const int bx = cx1 + g.cell_w < x + w ? cx1 + g.cell_w : x + w;
                const int by = cy1 + g.cell_h < y + h ? cy1 + g.cell_h : y + h;
                for (int py = ay; py < by && !hits; py++)
                    for (int qx = ax; qx < bx; qx++)
                        if ((px[(py - y) * w + (qx - x)] >> 24) >= 96) { hits++; break; }
            }
        const uint64_t now = airy_mono_ms();
        if (hits) canopy_hit_at[side] = now;
        const bool yield = canopy_hit_at[side] && now - canopy_hit_at[side] <= CANOPY_YIELD_HOLD_MS;
        if (yield != canopy_yielded[side]) {
            LOGI("AIRY Canopy %s wing %s", side ? "right" : "left",
                 yield ? "yields: FC OSD glyphs under it" : "back: FC OSD clear");
            if (yield) canopy_yield_count++;
            canopy_yielded[side] = yield;
        }
        if (yield) airy_canopy_view_hide_wing(layer, side == 0);
    }
}

void airy_diag_overlay_update(uint8_t is_fhd, bool osd_visible) {
    /* Diagnostics V3 opened from the menu takes the Canopy's place until it is
     * closed: it has the dial, so it must be the thing on screen. */
    const bool canopy = (airy_studio_canopy_active() ||
        (g_setting.airy.profile==AIRY_PROFILE_CANOPY && g_setting.airy.canopy_hud && !airy_studio_active())) && osd_visible;
    const bool enabled = (g_setting.airy.diag_enabled && osd_visible) || airy_studio_active() || canopy;
    airy_metrics_enable(enabled);
    airy_metrics_video_enable(airy_studio_active() && !airy_studio_canopy_active());
    if (!enabled) {
        airy_diag_overlay_hide();
        last_refresh_ms = 0;
        return;
    }
    /* Another source: what was hidden for HDZero is shown at once, not at the
     * next refresh. */
    if (g_source_info.source != SOURCE_HDZERO) osd_fc_set_mask(NULL, NULL);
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
#ifdef EMULATOR_BUILD
    /* AIRYFIRM stability: what one Canopy refresh costs, logged every 10 s. */
    static uint64_t perf_report;
    static uint32_t perf_n, perf_renders0;
    static double perf_sum, perf_max;
    const uint64_t perf_t0 = airy_mono_ms();
    struct timespec pa, pb;
    clock_gettime(CLOCK_MONOTONIC, &pa);
#endif
    if(canopy) {
        const int i = is_fhd ? 1 : 0;
        if(layer->label) lv_obj_add_flag(layer->label,LV_OBJ_FLAG_HIDDEN);
        if(!airy_studio_active()) airy_studio_hide();
        static airy_metrics_t m;
        airy_metrics_snapshot(&m);
        /* Phase 3: the FC's telemetry, read from its own OSD glyphs. The
         * grid is copied first: the UART thread writes it row by row. The
         * variant counts only once a VTX configuration packet has said it. */
        static airy_fc_telem_t fc;
        static bool fc_ready;
        static uint16_t grid[HD_VMAX][HD_HMAX];
        if (!fc_ready) { airy_fc_telem_reset(&fc); fc_ready = true; }
        const uint64_t now = airy_mono_ms();
        uint32_t age = 0;
        uint64_t grid_at = fc_osd_grid_age(now, &age) && age <= now ? now - age : 0;
        /* Not m.osd_at: the VTX's own configuration packets count there, and
         * keep coming without an FC. Rows are resent even when unchanged. */
        memcpy(grid, fc_osd, sizeof(grid));
        airy_fc_osd_parse(&grid[0][0], HD_VMAX, HD_HMAX, camera_video_is_reported() ? fc_variant : NULL,
                          grid_at, now, &fc);
        airy_canopy_panel_t l, r;
        airy_canopy_bind(&snap, &m, &fc, now, &l, &r);
        const bool ratio43 = airy_canopy_ratio43();
        const bool studio = airy_studio_canopy_active();
        const airy_canopy_layout_t *layout = airy_studio_canopy_layout(ratio43);
        /* Hybrid keeps Betaflight's own OSD for the aircraft: the left wing
         * (the aircraft's) stays off unless it is being edited. */
        const bool show_l = layout->panel[0].enabled && (studio || !g_setting.airy.canopy_hybrid);
        const bool show_r = layout->panel[1].enabled;
        airy_canopy_view_show(i, ratio43, &l, show_l, &r, show_r, 1.0f,
                              (uint8_t)layout->panel[0].opacity, (uint8_t)layout->panel[1].opacity);
        /* Full Canopy: Betaflight's telemetry is blanked (airy_fc_mask.h: the
         * telemetry only, every message stays) while all of this holds, and
         * shown again as soon as one does not: HDZero is the source, the
         * grid is Betaflight's and changing, it is not one of Betaflight's own
         * screens (stick menu, statistics, boot), and the aircraft's wing is
         * really on screen in its place. */
        static uint8_t hide[HD_VMAX][HD_HMAX];
        int wx, wy, ww, wh;
        const uint32_t *wpx;
        bool mask = !studio && !g_setting.airy.canopy_hybrid && snap.source == AIRY_SRC_HDZERO &&
                    fc.status == 0 && !fc.still && !fc.fc_screen &&
                    airy_canopy_view_wing(i, true, &wx, &wy, &ww, &wh, &wpx);
        if (mask) airy_fc_mask_build(&grid[0][0], HD_VMAX, HD_HMAX, &hide[0][0]);
        if (studio) airy_studio_update(&snap,i);
        else {
            canopy_yield_to_fc(i, mask ? &hide[0][0] : NULL, &grid[0][0]);
            /* A message under the left wing hides the wing: the telemetry
             * has to come back with it. */
            if (mask && canopy_yielded[0]) {
                mask = false;
                canopy_yield_to_fc(i, NULL, NULL);
            }
        }
        /* Published once, decided: thread_osd never sees a step in between. */
        osd_fc_set_mask(mask ? &hide[0][0] : NULL, mask ? &grid[0][0] : NULL);
#ifdef EMULATOR_BUILD
        clock_gettime(CLOCK_MONOTONIC, &pb);
        {
            const double d = (pb.tv_sec - pa.tv_sec) * 1e3 + (pb.tv_nsec - pa.tv_nsec) / 1e6;
            extern FILE *airy_emu_trace;
            if (airy_emu_trace) fprintf(airy_emu_trace, "C %llu %.2f\n", (unsigned long long)perf_t0, d);
            perf_sum += d; perf_n++;
            if (d > perf_max) perf_max = d;
            if (!perf_report) perf_report = perf_t0;
            if (perf_t0 - perf_report >= 10000) {
                LOGI("AIRY canopy perf: refreshes=%u renders=%u avg=%.1fms max=%.1fms hidden=%d",
                     perf_n, airy_canopy_view_renders() - perf_renders0, perf_sum / perf_n, perf_max,
                     (int)osd_fc_hidden());
                perf_report = perf_t0; perf_n = 0; perf_sum = perf_max = 0;
                perf_renders0 = airy_canopy_view_renders();
            }
        }
#endif
        return;
    }
    airy_canopy_view_hide();
    osd_fc_set_mask(NULL, NULL);
    if(g_setting.airy.diag_v3 || airy_studio_active()) {
        if(!lv_obj_has_flag(layer->label,LV_OBJ_FLAG_HIDDEN)) lv_obj_add_flag(layer->label,LV_OBJ_FLAG_HIDDEN);
        airy_studio_update(&snap,is_fhd?1:0);
        return;
    }

    /* AIRYFIRM V0.6.1 (AF-04): keep the panel off the FC OSD glyphs. */
    static uint16_t cells[HD_VMAX * HD_HMAX];
    airy_fc_grid_t grid;
    osd_fc_grid_snapshot(is_fhd ? 1 : 0, cells, &grid.rows, &grid.cols,
                         &grid.cell_w, &grid.cell_h, &grid.off_x, &grid.off_y);
    grid.cells = cells;

    const int li = is_fhd ? 1 : 0;
    const bool is_43 = g_setting.osd.embedded_mode == EMBEDDED_4x3;
    const airy_diag_level_t wanted = g_setting.airy.diag_level;
    airy_diag_level_t lvl = wanted;
    airy_place_t place;
    char text[512];
    int x = 0, y = 0;
    /* Fallback 1: move to the nearest free spot. Fallback 2: fewer lines.
     * Fallback 3: yield to the FC OSD (hidden) until space frees up. The
     * stored settings are never changed, so every fallback reverts on its
     * own as soon as the user's corner is free again. */
    for (;;) {
        int w, h;
        airy_diag_format(&snap, lvl, text, sizeof(text));
        measure_label(layer->label, text, &w, &h);
        place = airy_diag_place(g_setting.airy.diag_pos, layer->w, layer->h, is_43, w, h, &grid,
                                have_pos[li], pos_x[li], pos_y[li], &x, &y);
        if (place != AIRY_PLACE_NONE || lvl == AIRY_DIAG_COMPACT)
            break;
        lvl = (airy_diag_level_t)(lvl - 1);
    }

    airy_diag_state_t state;
    if (place == AIRY_PLACE_NONE)
        state = AIRY_DIAG_STATE_YIELDED;
    else if (lvl != wanted)
        state = AIRY_DIAG_STATE_REDUCED;
    else if (place == AIRY_PLACE_MOVED)
        state = AIRY_DIAG_STATE_MOVED;
    else
        state = AIRY_DIAG_STATE_NORMAL;
    if (state != placement_state) {
        LOGI("AIRY diagnostics placement: %s (level %d of %d)", state_name(state), (int)lvl, (int)wanted);
        placement_state = state;
        if (state != AIRY_DIAG_STATE_NORMAL)
            fallback_count++;
    }

    if (state == AIRY_DIAG_STATE_YIELDED) {
        have_pos[li] = false;
        if (!lv_obj_has_flag(layer->label, LV_OBJ_FLAG_HIDDEN))
            lv_obj_add_flag(layer->label, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    /* Only touch LVGL when the text actually changed. */
    if (strcmp(lv_label_get_text(layer->label), text) != 0)
        lv_label_set_text(layer->label, text);

    /* Theme accent normally; amber while a fallback is active, so a moved
     * or shortened panel is recognisable as such. */
    const uint32_t border = state == AIRY_DIAG_STATE_NORMAL ? airy_theme_hex(AIRY_ROLE_ACCENT)
                                                             : AIRY_DIAG_FALLBACK_BORDER;
    if (border != applied_border[li]) {
        lv_obj_set_style_border_color(layer->label, lv_color_hex(border), 0);
        applied_border[li] = border;
    }

    if (!have_pos[li] || pos_x[li] != x || pos_y[li] != y)
        lv_obj_set_pos(layer->label, x, y);
    have_pos[li] = true;
    pos_x[li] = x;
    pos_y[li] = y;
    if (lv_obj_has_flag(layer->label, LV_OBJ_FLAG_HIDDEN))
        lv_obj_clear_flag(layer->label, LV_OBJ_FLAG_HIDDEN);
}

airy_diag_state_t airy_diag_overlay_state(void) {
    return placement_state;
}
