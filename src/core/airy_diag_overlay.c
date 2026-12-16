#include "core/airy_diag_overlay.h"

/* Canopy geometry below follows gehee/kestrel-gnd hud/hud_canopy.cpp and
 * ui/canopy.hpp (GPL-3.0). The original Diagnostics code is retained.
 * See docs/licenses/kestrel-gnd-GPL-3.0.txt and the projection port notice.
 */

#include <stdio.h>
#include <string.h>
#include <math.h>

#include <log/log.h>

#include "core/airy_diag.h"
#include "core/airy_metrics.h"
#include "core/airy_canopy_projection.h"
#include "core/airy_canopy_text.h"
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
typedef struct {
    lv_obj_t *root, *rail[2], *rail_gap, *headline, *unit, *state, *detail,
             *track_name, *track2_name, *foot, *foot2, *icon, *segments[32];
    lv_point_t rail_points[2][2],rail_gap_points[2],segment_points[32][2];
    airy_canopy_text_t projected_text[9];
} canopy_panel_t;
static canopy_panel_t canopy_panel[2][2]; /* display, left/right */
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

static void canopy_label_style(lv_obj_t *o,const lv_font_t *font, uint32_t color) {
    lv_obj_set_style_text_font(o,font,0);
    lv_obj_set_style_text_color(o,lv_color_hex(color),0);
    lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,0);
    lv_obj_set_style_pad_all(o,0,0);
    lv_obj_clear_flag(o,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
}
static void label_text(lv_obj_t *o,const char *s) {
    if(strcmp(lv_label_get_text(o),s)) lv_label_set_text(o,s);
}

static void canopy_panel_create(canopy_panel_t *p,lv_obj_t *parent,bool fhd) {
    p->root=lv_obj_create(parent);
    lv_obj_set_style_bg_opa(p->root,LV_OPA_TRANSP,0);
    lv_obj_set_style_border_width(p->root,0,0);
    lv_obj_set_style_pad_all(p->root,0,0);
    lv_obj_clear_flag(p->root,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    for(int k=0;k<2;k++) {
        p->rail[k]=lv_line_create(p->root);
        lv_obj_set_style_line_color(p->rail[k],lv_color_hex(k?0xFFFFFF:0xE52535),0);
        lv_obj_set_style_line_width(p->rail[k],fhd?3:2,0);
        lv_obj_set_style_line_opa(p->rail[k],LV_OPA_80,0);
    }
    p->rail_gap=lv_line_create(p->root);
    lv_obj_set_style_line_color(p->rail_gap,lv_color_hex(0xE52535),0);
    lv_obj_set_style_line_width(p->rail_gap,fhd?3:2,0);
    lv_obj_set_style_line_opa(p->rail_gap,LV_OPA_80,0);
    const lv_font_t *big=fhd?&lv_font_montserrat_48:&lv_font_montserrat_36;
    const lv_font_t *small=fhd?&lv_font_montserrat_24:&lv_font_montserrat_16;
    const lv_font_t *row=fhd?&lv_font_montserrat_18:&lv_font_montserrat_12;
    p->headline=lv_label_create(p->root); canopy_label_style(p->headline,big,0xFFFFFF);
    p->unit=lv_label_create(p->root); canopy_label_style(p->unit,small,0xD8D8D8);
    p->state=lv_label_create(p->root); canopy_label_style(p->state,row,0xE52535);
    p->detail=lv_label_create(p->root); canopy_label_style(p->detail,row,0xFFFFFF);
    p->track_name=lv_label_create(p->root); canopy_label_style(p->track_name,row,0xD8D8D8);
    p->track2_name=lv_label_create(p->root); canopy_label_style(p->track2_name,row,0xD8D8D8);
    p->foot=lv_label_create(p->root); canopy_label_style(p->foot,row,0xD8D8D8);
    p->foot2=lv_label_create(p->root); canopy_label_style(p->foot2,row,0xD8D8D8);
    p->icon=lv_label_create(p->root);
    canopy_label_style(p->icon,LV_FONT_DEFAULT,0xE52535);
    for(int j=0;j<32;j++) {
        p->segments[j]=lv_line_create(p->root);
        lv_obj_set_style_line_width(p->segments[j],j<20?(fhd?8:6):(fhd?4:3),0);
        lv_obj_clear_flag(p->segments[j],LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    }
    lv_obj_add_flag(p->root,LV_OBJ_FLAG_HIDDEN);
}

static lv_point_t canopy_point(int sw,int sh,bool left,float x,float y,float xs,int dx,int dy) {
    airy_canopy_point_t p=airy_canopy_project_design(sw,sh,left,x*xs,y,1.f);
    return (lv_point_t){(lv_coord_t)(p.x+dx+.5f),(lv_coord_t)(p.y+dy+.5f)};
}
static void canopy_text(canopy_panel_t *p,int idx,lv_obj_t *source,
                        int sw,int sh,bool left,float x,float y,
                        float xs,int dx,int dy,uint8_t opacity) {
    airy_canopy_text_render(&p->projected_text[idx],p->root,source,
                            sw,sh,left,x*xs,y,dx,dy,opacity);
}
static void canopy_panel_geometry(canopy_panel_t *p,const airy_widget_t *w,
                                  bool fhd,bool right,int filled,int thin_filled) {
    int sw=layers[fhd?1:0].w,sh=layers[fhd?1:0].h;
    bool left=!right;
    int unit=fhd?3:2;
    int dx=(w->x-(right?918:12))*unit/2;
    int dy=(w->y-(right?500:510))*unit/2;
    float xs=(float)w->width/(right?350.f:296.f);
    lv_obj_set_pos(p->root,0,0);
    lv_obj_set_size(p->root,sw,sh);
    const lv_font_t *state_font=lv_obj_get_style_text_font(p->state,LV_PART_MAIN);
    float label_design=(float)lv_txt_get_width(lv_label_get_text(p->state),
        strlen(lv_label_get_text(p->state)),state_font,0,LV_TEXT_FLAG_NONE)/(fhd?1.5f:1.f);
    float gap_a=57.f,gap_b=65.f+label_design+10.f;
    if(gap_b>220.f) gap_b=220.f;
    for(int k=0;k<2;k++) {
        float y=k?596.f:456.f;
        p->rail_points[k][0]=canopy_point(sw,sh,left,-60.f,y,xs,dx,dy);
        p->rail_points[k][1]=canopy_point(sw,sh,left,k?252.f:gap_a,y,xs,dx,dy);
        lv_line_set_points(p->rail[k],p->rail_points[k],2);
        lv_obj_set_style_line_opa(p->rail[k],w->opacity,0);
    }
    p->rail_gap_points[0]=canopy_point(sw,sh,left,gap_b,456.f,xs,dx,dy);
    p->rail_gap_points[1]=canopy_point(sw,sh,left,252.f,456.f,xs,dx,dy);
    lv_line_set_points(p->rail_gap,p->rail_gap_points,2);
    lv_obj_set_style_line_opa(p->rail_gap,w->opacity,0);
    canopy_text(p,0,p->headline,sw,sh,left,14.f,512.f,xs,dx,dy,w->opacity);
    canopy_text(p,1,p->unit,sw,sh,left,right?90.f:95.f,512.f,xs,dx,dy,w->opacity);
    canopy_text(p,2,p->track_name,sw,sh,left,14.f,527.f,xs,dx,dy,w->opacity);
    canopy_text(p,3,p->track2_name,sw,sh,left,14.f,537.f,xs,dx,dy,w->opacity);
    canopy_text(p,4,p->state,sw,sh,left,65.f,456.f,xs,dx,dy,w->opacity);
    canopy_text(p,5,p->detail,sw,sh,left,35.f,560.f,xs,dx,dy,w->opacity);
    canopy_text(p,6,p->foot,sw,sh,left,35.f,584.f,xs,dx,dy,w->opacity);
    canopy_text(p,7,p->foot2,sw,sh,left,35.f,596.f,xs,dx,dy,w->opacity);
    canopy_text(p,8,p->icon,sw,sh,left,14.f,560.f,xs,dx,dy,w->opacity);
    for(int j=0;j<32;j++) {
        bool thin=j>=20; int idx=thin?j-20:j;
        float x0=78.f+idx*(thin?15.f:9.f),y=thin?534.f:525.f;
        p->segment_points[j][0]=canopy_point(sw,sh,left,x0,y,xs,dx,dy);
        p->segment_points[j][1]=canopy_point(sw,sh,left,x0+(thin?10.f:6.f),y,xs,dx,dy);
        lv_line_set_points(p->segments[j],p->segment_points[j],2);
        float gain=airy_canopy_project_gain_design(sw,sh,left,x0*xs,y,1.f);
        int line_width=(int)((thin?(fhd?4.f:3.f):(fhd?8.f:6.f))*gain+.5f);
        if(line_width<1) line_width=1;
        lv_obj_set_style_line_width(p->segments[j],line_width,0);
        lv_obj_set_style_line_color(p->segments[j],lv_color_hex(
            j<20&&j<filled?0xE52535:j>=20&&idx<thin_filled?0xFFFFFF:0x48484B),0);
        lv_obj_set_style_line_opa(p->segments[j],w->opacity,0);
    }
    if(w->enabled || airy_studio_canopy_active()) lv_obj_clear_flag(p->root,LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(p->root,LV_OBJ_FLAG_HIDDEN);
}

void airy_diag_overlay_init(lv_obj_t *layer_hd, int hd_w, int hd_h,
                            lv_obj_t *layer_fhd, int fhd_w, int fhd_h) {
    airy_studio_init(layer_hd,layer_fhd);
    lv_obj_t *parents[2] = {layer_hd, layer_fhd};
    int ws[2] = {hd_w, fhd_w}, hs[2] = {hd_h, fhd_h};
    for (int i = 0; i < 2; i++) {
        layers[i].w = ws[i];
        layers[i].h = hs[i];
        layers[i].label = parents[i] ? lv_label_create(parents[i]) : NULL;
        if(parents[i]) for(int j=0;j<2;j++) canopy_panel_create(&canopy_panel[i][j],parents[i],i==1);
        if (layers[i].label) {
            lv_label_set_text(layers[i].label, "");
            style_label(layers[i].label, i == 1);
        }
    }
    dirty = true;
}

void airy_diag_overlay_hide(void) {
    airy_studio_hide();
    for (int i = 0; i < 2; i++) {
        have_pos[i] = false;
        for(int j=0;j<2;j++) if(canopy_panel[i][j].root)
            lv_obj_add_flag(canopy_panel[i][j].root,LV_OBJ_FLAG_HIDDEN);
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

void airy_diag_overlay_update(uint8_t is_fhd, bool osd_visible) {
    const bool canopy = (airy_studio_canopy_active() ||
        (g_setting.airy.profile==AIRY_PROFILE_CANOPY && g_setting.airy.canopy_hud)) && osd_visible;
    const bool enabled = (g_setting.airy.diag_enabled && osd_visible) || airy_studio_active() || canopy;
    airy_metrics_enable(enabled);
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
    if(canopy) {
        int i=is_fhd?1:0;
        if(layer->label) lv_obj_add_flag(layer->label,LV_OBJ_FLAG_HIDDEN);
        if(!airy_studio_active()) airy_studio_hide();
        airy_metrics_t m; airy_metrics_snapshot(&m);
        uint64_t now=airy_mono_ms();
        const airy_rx_t *r0=&m.rx[0],*r1=&m.rx[1];
        char vlq[12],dlq0[12],dlq1[12],rssi0[20],rssi1[20];
        if(snap.vlq>=0) snprintf(vlq,sizeof(vlq),"%d/8",snap.vlq); else snprintf(vlq,sizeof(vlq),"N/A");
        if(airy_fresh(r0->rssi_at,now)) { snprintf(dlq0,sizeof(dlq0),"%u",r0->dlq); snprintf(rssi0,sizeof(rssi0),"%u/%u",r0->rssi[0],r0->rssi[1]); }
        else { snprintf(dlq0,sizeof(dlq0),"N/A"); snprintf(rssi0,sizeof(rssi0),"N/A"); }
        if(airy_fresh(r1->rssi_at,now)) { snprintf(dlq1,sizeof(dlq1),"%u",r1->dlq); snprintf(rssi1,sizeof(rssi1),"%u/%u",r1->rssi[0],r1->rssi[1]); }
        else { snprintf(dlq1,sizeof(dlq1),"N/A"); snprintf(rssi1,sizeof(rssi1),"N/A"); }
        canopy_panel_t *l=&canopy_panel[i][0],*r=&canopy_panel[i][1];
        label_text(l->headline,"--");
        label_text(l->unit,"FC V");
        label_text(l->track_name,"CELL --");
        label_text(l->track2_name,"SAG --");
        label_text(l->state,"FC N/A");
        label_text(l->detail,"DISPLAYPORT OSD");
        label_text(l->foot,"TYPED DATA N/A");
        label_text(l->foot2,"");
        label_text(l->icon,LV_SYMBOL_BATTERY_EMPTY);
        char text[120];
        int dlq_min=-1;
        if(airy_fresh(r0->rssi_at,now) && airy_fresh(r1->rssi_at,now))
            dlq_min=r0->dlq<r1->dlq?r0->dlq:r1->dlq;
        if(dlq_min>=0 && dlq_min<=100) snprintf(text,sizeof(text),"%d",dlq_min);
        else snprintf(text,sizeof(text),"N/A");
        label_text(r->headline,text);
        label_text(r->unit,"DLQ%");
        label_text(r->track_name,"DLQ");
        snprintf(text,sizeof(text),"VLQ %s",vlq); label_text(r->track2_name,text);
        snprintf(text,sizeof(text),"LOCK %s",snap.llock?"ON":"OFF"); label_text(r->state,text);
        snprintf(text,sizeof(text),"D%s/%s R%s/%s",dlq0,dlq1,rssi0,rssi1); label_text(r->detail,text);
        snprintf(text,sizeof(text),"%s %s RX/LINK N/A",snap.channel,
                 snap.cam_reported?airy_diag_video_mode_name(snap.cam_mode):"MODE N/A");
        label_text(r->foot,text);
        label_text(r->foot2,"");
        label_text(r->icon,"RF");
        bool ratio43=g_setting.osd.embedded_mode==EMBEDDED_4x3;
        const airy_canopy_layout_t *layout=airy_studio_canopy_layout(ratio43);
        canopy_panel_geometry(l,&layout->panel[0],is_fhd,false,0,0);
        if(g_setting.airy.canopy_hybrid && !airy_studio_canopy_active())
            lv_obj_add_flag(l->root,LV_OBJ_FLAG_HIDDEN);
        int rf_segments=0;
        if(airy_fresh(r0->rssi_at,now) && airy_fresh(r1->rssi_at,now)) {
            int min_dlq=r0->dlq<r1->dlq?r0->dlq:r1->dlq;
            rf_segments=min_dlq<=100?min_dlq*20/100:0;
        }
        canopy_panel_geometry(r,&layout->panel[1],is_fhd,true,rf_segments,
                              snap.vlq>=0&&snap.vlq<=8?snap.vlq*12/8:0);
        if(!airy_studio_canopy_active()) {
            static uint16_t canopy_cells[HD_VMAX*HD_HMAX];
            airy_fc_grid_t grid;
            osd_fc_grid_snapshot(i,canopy_cells,&grid.rows,&grid.cols,&grid.cell_w,
                                 &grid.cell_h,&grid.off_x,&grid.off_y);
            grid.cells=canopy_cells;
            int scale=is_fhd?3:2;
            for(int j=0;j<2;j++) {
                const airy_widget_t *w=&layout->panel[j];
                if(airy_diag_fc_overlap(&grid,w->x*scale/2,w->y*scale/2,
                                        w->width*scale/2,200*scale/2)>0) {
                    bool placed=false;
                    /* Hybrid keeps Betaflight's glyphs.  If the RF wing
                     * collides, look for a free position on the same edge;
                     * never cover FC text or alter its stored layout. */
                    if(g_setting.airy.canopy_hybrid && j==1) {
                        for(int delta=40;delta<=400;delta+=40) {
                            airy_widget_t trial=*w;
                            trial.y=w->y-delta;
                            if(trial.y<8) break;
                            if(airy_diag_fc_overlap(&grid,trial.x*scale/2,
                                    trial.y*scale/2,trial.width*scale/2,
                                    200*scale/2)==0) {
                                canopy_panel_geometry(r,&trial,is_fhd,true,
                                    rf_segments,snap.vlq>=0&&snap.vlq<=8?
                                    snap.vlq*12/8:0);
                                placed=true; break;
                            }
                        }
                    }
                    if(!placed) lv_obj_add_flag(canopy_panel[i][j].root,LV_OBJ_FLAG_HIDDEN);
                }
            }
        }
        for(int j=0;j<2;j++) if(canopy_panel[1-i][j].root)
            lv_obj_add_flag(canopy_panel[1-i][j].root,LV_OBJ_FLAG_HIDDEN);
        if(airy_studio_canopy_active()) airy_studio_update(&snap,i);
        return;
    }
    for(int i=0;i<2;i++) {
        for(int j=0;j<2;j++) if(canopy_panel[i][j].root)
            lv_obj_add_flag(canopy_panel[i][j].root,LV_OBJ_FLAG_HIDDEN);
    }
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
