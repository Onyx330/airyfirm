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
#include <minIni.h>
#include "core/airy_fc_osd.h"
#include "ui/airy_canopy_splash.h"
#include "ui/airy_canopy_view.h"
#include "ui/airy_diag_studio.h"
#include "core/app_state.h"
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

_Static_assert(NCT_TEMP_READ_ERROR == AIRY_DIAG_SENSOR_READ_ERROR,
               "airy_diag must recognise the NCT75 read-error result");

static uint32_t last_refresh_ms;
static uint32_t sample_count;
static bool dirty = true;
void airy_diag_overlay_init(lv_obj_t *layer_hd, int hd_w, int hd_h,
                            lv_obj_t *layer_fhd, int fhd_w, int fhd_h) {
    airy_studio_init(layer_hd,layer_fhd);
    airy_canopy_view_init(layer_hd, hd_w, hd_h, layer_fhd, fhd_w, fhd_h);
    dirty = true;
}

#ifdef EMULATOR_BUILD
/* What the two wings say, for the tests: value, unit and bar by name. */
char airy_canopy_emu_words[2][256];
static void emu_words(int side, const airy_canopy_panel_t *p) {
    char *o = airy_canopy_emu_words[side];
    size_t n = 0;
    const size_t max = sizeof(airy_canopy_emu_words[0]);
    o[0] = 0;
#define SAY(...) do { if (n < max) n += (size_t)snprintf(o + n, max - n, __VA_ARGS__); } while (0)
    for (int i = 0; i < AIRY_CANOPY_FIGURES; i++)
        if (p->figures[i].shown) SAY("[%s%s]", p->figures[i].value, p->figures[i].unit);
    for (int i = 0; i < AIRY_CANOPY_TRACKS; i++)
        if (p->tracks[i].shown) SAY("<%s %d>", p->tracks[i].label, (int)(p->tracks[i].level * 100 + .5f));
    for (int i = 0; i < AIRY_CANOPY_ROWS; i++)
        if (p->rows[i].shown) {
            SAY("{");
            for (int k = 0; k < p->rows[i].nparts; k++) SAY("%s", p->rows[i].parts[k].text);
            SAY("}");
        }
    if (p->state[0]) SAY("!%s", p->state);
#undef SAY
}
#endif

static bool canopy_on;   /* canopy_wanted, or not (below) */

void airy_diag_overlay_hide(void) {
    canopy_on = false;
    airy_studio_hide();
    airy_canopy_view_drop();
    osd_fc_set_mask(NULL, NULL);   /* Betaflight's OSD is back whenever the Canopy is off */
}

void airy_diag_overlay_invalidate(void) {
    dirty = true;
    last_refresh_ms = 0;
    airy_studio_replace(); /* a new corner or detail level: search again from there */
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
    s->input_cells = g_battery.type;
    s->rec_active = dvr_is_recording;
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

/* Full Canopy is what the picture shows now. False sends the goggle's own OSD
 * and Betaflight's back at once, whatever the reason:
 *  - Normal is chosen, or the OSD is switched off by the button;
 *  - Diagnostics V3 has the dial: it must be the thing on screen;
 *  - the source is not HDZero: the Canopy has readings of nothing else. */
static bool canopy_wanted(bool osd_visible) {
    return g_setting.airy.canopy && osd_visible && !airy_studio_active() &&
           g_source_info.source == SOURCE_HDZERO;
}
bool airy_canopy_on(void) { return canopy_on; }

void airy_diag_overlay_update(uint8_t is_fhd, bool osd_visible) {
    if (airy_canopy_view_tick()) dirty = true;      /* arrived: paint and mask with the readings of now */
    /* Not the picture: nothing here is on screen. The wings stay as they are,
     * so that they come, or go, where it can be seen: back in the picture. */
    static bool was_video;
    const bool video = g_app_state == APP_STATE_VIDEO;
    if (video && !was_video) dirty = true;
    was_video = video;
    if (!video) {
        /* As the picture was left, so that it comes back without a flicker -
         * unless Normal has been chosen meanwhile. */
        if (!g_setting.airy.canopy) {
            canopy_on = false;
            osd_fc_set_mask(NULL, NULL);
        }
        airy_studio_hide();
        return;
    }
    /* The first drawing of the wings is the dear one: done under the boot screen,
     * which then leaves at once. They come in when it goes. */
    static bool was_covered;
    const bool covered = airy_canopy_splash_covers();
    if (was_covered && !covered) {
        airy_canopy_view_drop();
        dirty = true;
    }
    was_covered = covered;
    const bool canopy = airy_studio_canopy_active() || canopy_wanted(osd_visible);
    canopy_on = canopy && !airy_studio_canopy_active();
    const bool enabled = (g_setting.airy.diag_enabled && osd_visible) || airy_studio_active() || canopy;
    airy_metrics_enable(enabled);
    airy_metrics_video_enable((airy_studio_active() || g_setting.airy.diag_enabled) && !airy_studio_canopy_active());
    if (!enabled) {
        airy_studio_hide();
        airy_canopy_view_hide();
        osd_fc_set_mask(NULL, NULL);
        last_refresh_ms = 0;
        return;
    }
    /* Another source: what was hidden for HDZero is shown at once, not at the
     * next refresh. */
    if (g_source_info.source != SOURCE_HDZERO) osd_fc_set_mask(NULL, NULL);
    if (!airy_diag_due(true, lv_tick_get(), &last_refresh_ms) && !dirty)
        return;
    dirty = false;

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
        if(!airy_studio_active() && !g_setting.airy.diag_enabled) airy_studio_hide();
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
#ifdef EMULATOR_BUILD
        emu_words(0, &l);
        emu_words(1, &r);
#endif
        const bool ratio43 = airy_canopy_ratio43();
        const bool studio = airy_studio_canopy_active();
        const airy_canopy_layout_t *layout = airy_studio_canopy_layout(ratio43);
        const bool show_l = layout->panel[0].enabled;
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
        bool mask = !studio && snap.source == AIRY_SRC_HDZERO &&
                    fc.status == 0 && !fc.still && !fc.fc_screen &&
                    airy_canopy_view_wing(i, true, &wx, &wy, &ww, &wh, &wpx);
        /* Which texts are names, not messages; what a flight proved is kept. */
        static airy_fc_labels_t names;
        static bool names_loaded;
        char kept[512];
        if (!names_loaded) {
            names_loaded = true;
            if (ini_gets(AIRY_INI_SECTION, "fc_names", "", kept, sizeof(kept), SETTING_INI) > 0) airy_fc_labels_load(&names, kept);
        }
        if (fc.status != 0) airy_fc_labels_lost(&names);
        else if (!fc.fc_screen)
            airy_fc_labels_update(&names, &grid[0][0], HD_VMAX, HD_HMAX, fc.disarmed, fc.fly_s.have ? fc.fly_s.value : -1, now);
        if (names.dirty) {
            names.dirty = false;
            airy_fc_labels_save(&names, kept, sizeof(kept));
            ini_puts(AIRY_INI_SECTION, "fc_names", kept, SETTING_INI);
            LOGI("AIRY Canopy: a Betaflight name element was recognised");
        }
        if (mask) airy_fc_mask_build_named(&grid[0][0], HD_VMAX, HD_HMAX, &names, &hide[0][0]);
        if (studio) airy_studio_update(&snap,i,NULL,NULL);
        else {
            canopy_yield_to_fc(i, mask ? &hide[0][0] : NULL, &grid[0][0]);
            /* A message under the left wing hides the wing: the telemetry
             * has to come back with it. */
            if (mask && canopy_yielded[0]) {
                mask = false;
                canopy_yield_to_fc(i, NULL, NULL);
            }
        }
        /* Live Diagnostics beside the Canopy: clear of what stays on screen of
         * Betaflight's OSD, not of the telemetry blanked under the mask. */
        if (!studio && g_setting.airy.diag_enabled)
            airy_studio_update(&snap, i, mask ? &hide[0][0] : NULL, mask ? &grid[0][0] : NULL);
        /* Not before the wing stands there: until then Betaflight's own figures do. */
        if (!airy_canopy_view_settled(i, true)) mask = false;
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
    airy_studio_update(&snap, is_fhd ? 1 : 0, NULL, NULL);
}
