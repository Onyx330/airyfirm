#include "airy_diag_studio.h"
#include "core/airy_metrics.h"
#include "core/airy_layout.h"
#include "core/airy_canopy_layout.h"
#include "core/airy_v3_format.h"
#include "core/airy_diag_overlay.h"
#include "core/settings.h"
#include "core/app_state.h"
#include "core/osd.h"
#include "core/common.hh"
#include "ui/page_common.h"
#include "ui/ui_porting.h"
#include "ui/airy_theme.h"
#include <minIni.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>

typedef struct {
    lv_obj_t *widget[AIRY_WIDGETS],*panel,*title,*body,*help,*chart;
    lv_chart_series_t *series[4];
} studio_layer_t;
static studio_layer_t layers[2];
static airy_layout_t saved[3][2],draft;
static airy_canopy_layout_t canopy_saved[2],canopy_draft;
static bool active,editing,adjusting,full,multi,collapsed,canopy_mode;
static int level,ratio,tab,page,field,selected,window=10,step=4;
static const char *message="";
static const char *const fields[]={"Widget","Visible","X","Y","Width","Text size","Opacity","Theme","Background","Align","Move group X","Move group Y","Step","Mode","Reset layout","Save","Cancel"};
#define NFIELDS ((int)(sizeof(fields)/sizeof(fields[0])))

static void label_text(lv_obj_t *o,const char *s) { if(strcmp(lv_label_get_text(o),s)) lv_label_set_text(o,s); }
static const lv_font_t *font(int scale,int fhd) {
    if(fhd) return scale==0?&lv_font_montserrat_24:scale==1?&lv_font_montserrat_30:&lv_font_montserrat_36;
    return scale==0?&lv_font_montserrat_16:scale==1?&lv_font_montserrat_20:&lv_font_montserrat_24;
}
void airy_studio_init(lv_obj_t *hd,lv_obj_t *fhd) {
    for(int l=0;l<3;l++) for(int r=0;r<2;r++) airy_layout_load(&saved[l][r],l,r,SETTING_INI);
    for(int r=0;r<2;r++) airy_canopy_layout_load(&canopy_saved[r],r,SETTING_INI);
    lv_obj_t *parent[]={hd,fhd};
    for(int i=0;i<2;i++) {
        if(!parent[i]) continue;
        studio_layer_t *v=&layers[i];
        for(int j=0;j<AIRY_WIDGETS;j++) {
            v->widget[j]=lv_label_create(parent[i]);
            lv_obj_set_style_text_color(v->widget[j],lv_color_white(),0);
            lv_obj_set_style_pad_all(v->widget[j],4,0);
            lv_label_set_long_mode(v->widget[j],LV_LABEL_LONG_WRAP);
            lv_obj_add_flag(v->widget[j],LV_OBJ_FLAG_HIDDEN);
        }
        v->panel=lv_obj_create(parent[i]);
        lv_obj_set_style_bg_color(v->panel,lv_color_black(),0);
        lv_obj_set_style_bg_opa(v->panel,LV_OPA_70,0);
        lv_obj_set_style_pad_all(v->panel,8,0);
        lv_obj_set_style_border_width(v->panel,1,0);
        lv_obj_clear_flag(v->panel,LV_OBJ_FLAG_SCROLLABLE);
        v->title=lv_label_create(v->panel); v->body=lv_label_create(v->panel);
        v->help=lv_label_create(v->panel);
        lv_obj_t *labels[]={v->title,v->body,v->help};
        for(int j=0;j<3;j++) {
            lv_obj_set_style_text_color(labels[j],lv_color_white(),0);
            lv_obj_set_style_text_font(labels[j],font(0,i),0);
            lv_label_set_long_mode(labels[j],LV_LABEL_LONG_WRAP);
        }
        v->chart=lv_chart_create(v->panel);
        lv_chart_set_type(v->chart,LV_CHART_TYPE_LINE);
        lv_chart_set_point_count(v->chart,60);
        lv_chart_set_div_line_count(v->chart,2,3);
        lv_obj_set_style_size(v->chart,0,LV_PART_INDICATOR);
        uint32_t colors[]={0x70CFFF,0xFFD060,0x70FF90,0xF080FF};
        for(int j=0;j<4;j++) v->series[j]=lv_chart_add_series(v->chart,lv_color_hex(colors[j]),LV_CHART_AXIS_PRIMARY_Y);
        lv_obj_add_flag(v->panel,LV_OBJ_FLAG_HIDDEN);
    }
    airy_metrics_system_start();
}
bool airy_studio_active(void) { return active; }
bool airy_studio_canopy_active(void) { return active && canopy_mode; }
const airy_canopy_layout_t *airy_studio_canopy_layout(bool ratio43) {
    return active && canopy_mode && ratio==ratio43 ? &canopy_draft : &canopy_saved[ratio43];
}
void airy_studio_hide(void) {
    for(int i=0;i<2;i++) if(layers[i].panel) {
        lv_obj_add_flag(layers[i].panel,LV_OBJ_FLAG_HIDDEN);
        for(int j=0;j<AIRY_WIDGETS;j++) lv_obj_add_flag(layers[i].widget[j],LV_OBJ_FLAG_HIDDEN);
    }
}
void airy_studio_open(void) {
    canopy_mode=false;
    level=g_setting.airy.diag_level; ratio=g_setting.osd.embedded_mode==EMBEDDED_4x3;
    draft=saved[level][ratio]; active=true; editing=false; adjusting=false;
    tab=page=field=selected=0; full=multi=collapsed=false; message="";
    airy_diag_overlay_invalidate();
}
void airy_studio_open_canopy(void) {
    ratio=g_setting.osd.embedded_mode==EMBEDDED_4x3;
    canopy_draft=canopy_saved[ratio];
    canopy_mode=true; active=true; editing=true; adjusting=false;
    field=selected=0; step=4; message="";
    airy_diag_overlay_invalidate();
}
static void adjust(int d) {
    if(canopy_mode) {
        airy_widget_t *w=&canopy_draft.panel[selected];
        switch(field) {
        case 0: selected=1-selected; break;
        case 1: w->enabled=!w->enabled; break;
        case 2: w->x+=d*step; break;
        case 3: w->y+=d*step; break;
        case 4: w->width+=d*8; break;
        case 5: w->font+=d; break;
        case 6: w->opacity+=d*16; break;
        case 8: w->background=!w->background; break;
        case 12: step=step==4?20:4; break;
        }
        airy_canopy_layout_clamp(w);
        return;
    }
    airy_widget_t *w=&draft.widget[selected];
    switch(field) {
    case 0: selected=(selected+d+AIRY_WIDGETS)%AIRY_WIDGETS; break;
    case 1: w->enabled=!w->enabled; break;
    case 2: w->x+=d*step; break;
    case 3: w->y+=d*step; break;
    case 4: w->width+=d*8; break;
    case 5: w->font+=d; break;
    case 6: w->opacity+=d*16; break;
    case 7: w->theme+=d; break;
    case 8: w->background=!w->background; break;
    case 9: w->x=d>0?(ratio?1120:1280)-w->width-8:(ratio?168:8); break;
    case 10: case 11:
        for(int i=0;i<AIRY_WIDGETS;i++) if(draft.widget[i].enabled) {
            if(field==10) draft.widget[i].x+=d*step; else draft.widget[i].y+=d*step;
            airy_layout_clamp(&draft.widget[i],ratio);
        } break;
    case 12: step=step==4?20:4; break;
    case 13:
        level=(level+d+3)%3; draft=saved[level][ratio]; message="Mode changed: unsaved draft discarded"; break;
    }
    airy_layout_clamp(&draft.widget[selected],ratio);
}
bool airy_studio_input(int key) {
    pthread_mutex_lock(&lvgl_mutex);
    if(!active || g_app_state!=APP_STATE_VIDEO) { pthread_mutex_unlock(&lvgl_mutex); return false; }
    if(key==AV3_BACK) {
        active=false; editing=false; canopy_mode=false; airy_studio_hide(); airy_diag_overlay_invalidate();
    } else if(key==AV3_FUNC) {
        if(!canopy_mode) editing=!editing;
        adjusting=false; message="";
    } else if(editing) {
        if(key==AV3_CLICK) {
            if(canopy_mode && field==14) { airy_canopy_layout_default(&canopy_draft,ratio); message="Defaults staged; Save to keep"; }
            else if(canopy_mode && field==15) {
                if(airy_canopy_layout_save(&canopy_draft,ratio,SETTING_INI)) {
                    canopy_saved[ratio]=canopy_draft; message="Saved"; active=false; canopy_mode=false;
                } else message="Save failed; previous layout retained";
            } else if(canopy_mode && field==16) { canopy_draft=canopy_saved[ratio]; active=false; canopy_mode=false; }
            else if(field==14) { airy_layout_default(&draft,level,ratio); message="Defaults staged; Save to keep"; }
            else if(field==15) {
                if(airy_layout_save(&draft,level,ratio,SETTING_INI)) {
                    saved[level][ratio]=draft;
                    if(ini_putl(AIRY_INI_SECTION,"diag_v3",1,SETTING_INI) &&
                       airy_settings_put_diag_enabled(&g_setting.airy,true,SETTING_INI) &&
                       airy_settings_put_diag_level(&g_setting.airy,level,SETTING_INI)) {
                        g_setting.airy.diag_v3=true; message="Saved"; editing=false;
                    } else message="Layout saved; activation failed";
                } else message="Save failed; previous layout retained";
            } else if(field==16) { draft=saved[level][ratio]; editing=false; message="Cancelled"; }
            else adjusting=!adjusting;
        } else if(key==AV3_UP || key==AV3_DOWN) {
            int d=key==AV3_UP?-1:1;
            if(adjusting) adjust(d); else {
                field=(field+d+NFIELDS)%NFIELDS;
                if(canopy_mode && (field==7 || field==9 || field==10 || field==11 || field==13)) field=d>0?14:6;
            }
        }
    } else {
        if(key==AV3_UP) { tab=(tab+AIRY_TABS-1)%AIRY_TABS; page=0; full=multi=collapsed=false; }
        if(key==AV3_DOWN) { tab=(tab+1)%AIRY_TABS; page=0; full=multi=collapsed=false; }
        if(key==AV3_CLICK) {
            /* All controls reachable by dial: subpage, history, collapse, fullscreen, multi. */
            page=(page+1)%8;
            window=page==2?10:page==3?30:60;
            collapsed=page==5; full=page==6; multi=page==7;
        }
    }
    pthread_mutex_unlock(&lvgl_mutex); return true;
}
static void chart_update(studio_layer_t *v,const airy_metrics_t *m,uint64_t now) {
    lv_chart_set_range(v->chart,LV_CHART_AXIS_PRIMARY_Y,0,tab==1?255:8);
    for(int p=0;p<60;p++) {
        uint64_t target=now>(uint64_t)(59-p)*window*1000/60?now-(uint64_t)(59-p)*window*1000/60:0;
        const airy_history_t *found=NULL;
        for(unsigned j=0;j<m->count;j++) {
            const airy_history_t *h=&m->history[j];
            if(h->at<=target && target-h->at<500 && (!found || h->at>found->at)) found=h;
        }
        for(int k=0;k<4;k++) {
            int value=-1;
            if(found) value=tab==1?found->rssi[k]:k==0?found->vlq:k==1?found->dlq[0]:k==2?found->dlq[1]:found->valid<0?-1:found->valid*8;
            lv_chart_set_value_by_id(v->chart,v->series[k],p,value<0?LV_CHART_POINT_NONE:value);
        }
    }
    lv_chart_refresh(v->chart);
}
void airy_studio_update(const airy_diag_snapshot_t *s,int fhd) {
    for(int i=0;i<2;i++) if(i!=fhd && layers[i].panel) {
        lv_obj_add_flag(layers[i].panel,LV_OBJ_FLAG_HIDDEN);
        for(int j=0;j<AIRY_WIDGETS;j++) lv_obj_add_flag(layers[i].widget[j],LV_OBJ_FLAG_HIDDEN);
    }
    if(!layers[fhd].panel) return;
    if(canopy_mode) {
        studio_layer_t *v=&layers[fhd]; int scale=fhd?3:2;
        for(int j=0;j<AIRY_WIDGETS;j++) lv_obj_add_flag(v->widget[j],LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(v->panel,ratio?960*scale/2:760*scale/2,60*scale/2);
        lv_obj_set_size(v->panel,490*scale/2,350*scale/2);
        lv_obj_set_width(v->title,460*scale/2);
        lv_obj_set_pos(v->body,0,28*scale/2); lv_obj_set_width(v->body,460*scale/2);
        lv_obj_set_pos(v->help,0,290*scale/2); lv_obj_set_width(v->help,460*scale/2);
        lv_obj_add_flag(v->chart,LV_OBJ_FLAG_HIDDEN);
        label_text(v->title,"AIRY CANOPY | WIDGET EDITOR");
        const airy_widget_t *w=&canopy_draft.panel[selected]; char buf[512];
        snprintf(buf,sizeof(buf),"> %s\nPanel %s | Visible %d\nX %d  Y %d  Width %d\nText %d  Opacity %d\nBackground %d  Step %d\n\nReset / Save / Cancel\n%s",
            fields[field],selected?"RIGHT RF":"LEFT FC",w->enabled,w->x,w->y,w->width,w->font,w->opacity,w->background,step,message);
        label_text(v->body,buf);
        label_text(v->help,"Dial: select/change | Enter: edit/confirm\nHold Enter: close");
        lv_obj_clear_flag(v->panel,LV_OBJ_FLAG_HIDDEN);
        return;
    }
    static airy_metrics_t m; airy_metrics_snapshot(&m);
    uint64_t now=airy_mono_ms();
    /* V3 uses timestamped receiver/sensor publications, not the legacy globals. */
    airy_diag_snapshot_t coherent=*s;
    bool config=airy_fresh(m.config_at,now);
    coherent.cam_reported=config;
    coherent.cam_mode=config?m.mode:-1; coherent.cam_43=m.ratio43;
    coherent.vtx_temp_raw=config?m.vtx_temp:0;
    coherent.goggle_temp_decic=airy_fresh(m.sensor_at,now)?airy_diag_goggle_temp(m.temperature):AIRY_DIAG_TEMP_UNKNOWN;
    coherent.fan_level=airy_fresh(m.sensor_at,now)?m.fan:-1;
    coherent.input_mv=airy_fresh(m.sensor_at,now)?m.input_mv:-1;
    coherent.overheat=airy_fresh(m.sensor_at,now) && m.thermal;
    s=&coherent;
    studio_layer_t *v=&layers[fhd]; int scale=fhd?3:2;
    int l=active?level:g_setting.airy.diag_level, r=g_setting.osd.embedded_mode==EMBEDDED_4x3;
    const airy_layout_t *layout=editing?&draft:&saved[l][r];
    static uint16_t cells[4096];
    airy_fc_grid_t grid;
    osd_fc_grid_snapshot(fhd,cells,&grid.rows,&grid.cols,&grid.cell_w,&grid.cell_h,&grid.off_x,&grid.off_y);
    grid.cells=cells;
    char text[1536];
    if(!active) lv_obj_add_flag(v->panel,LV_OBJ_FLAG_HIDDEN);
    for(int i=0;i<AIRY_WIDGETS;i++)
        if((active && !editing && !multi) || (!layout->widget[i].enabled && !(editing && i==selected)))
            lv_obj_add_flag(v->widget[i],LV_OBJ_FLAG_HIDDEN);
    /* In interactive mode the selected engineering tab is never automatically reduced. */
    if(!active || editing || multi) for(int i=0;i<AIRY_WIDGETS;i++) {
        airy_widget_t w=layout->widget[i]; airy_layout_clamp(&w,r);
        if(!w.enabled && !(editing && i==selected)) continue;
        airy_v3_widget(i,s,&m,now,text,sizeof(text));
        if(editing && i==selected) { size_t n=strlen(text); snprintf(text+n,sizeof(text)-n,"\n[%s]",airy_widget_names[i]); }
        label_text(v->widget[i],text);
        lv_obj_set_pos(v->widget[i],w.x*scale/2,w.y*scale/2);
        lv_obj_set_width(v->widget[i],w.width*scale/2);
        lv_obj_set_style_text_font(v->widget[i],font(w.font,fhd),0);
        const uint32_t colors[]={0xFFFFFF,0x70CFFF,0x70FF90,0xFFD060,0xF080FF,0xFF9090};
        lv_obj_set_style_text_color(v->widget[i],lv_color_hex(colors[w.theme]),0);
        lv_obj_set_style_bg_color(v->widget[i],lv_color_black(),0);
        lv_obj_set_style_bg_opa(v->widget[i],w.background?w.opacity:LV_OPA_TRANSP,0);
        lv_obj_update_layout(v->widget[i]);
        bool overlaps=airy_diag_fc_overlap(&grid,w.x*scale/2,w.y*scale/2,lv_obj_get_width(v->widget[i]),lv_obj_get_height(v->widget[i]))>0;
        if(overlaps && !editing) lv_obj_add_flag(v->widget[i],LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(v->widget[i],LV_OBJ_FLAG_HIDDEN);
    }
    if(!active) return;
    int width=full?1100:510, height=full?560:390;
    lv_obj_set_pos(v->panel,(full?90:740)*scale/2,72*scale/2);
    lv_obj_set_size(v->panel,width*scale/2,height*scale/2);
    lv_obj_set_width(v->title,(width-20)*scale/2);
    lv_obj_set_pos(v->body,0,28*scale/2); lv_obj_set_width(v->body,(width-20)*scale/2);
    lv_obj_set_pos(v->help,0,(height-60)*scale/2); lv_obj_set_width(v->help,(width-20)*scale/2);
    lv_obj_add_flag(v->chart,LV_OBJ_FLAG_HIDDEN);
    if(editing) {
        snprintf(text,sizeof(text),"EDIT %s | %s | %s",l==0?"Compact":l==1?"Standard":"Advanced",r?"4:3":"16:9",adjusting?"ADJUST":"SELECT"); label_text(v->title,text);
        const airy_widget_t *w=&draft.widget[selected];
        snprintf(text,sizeof(text),"> %s\nWidget %s | Visible %d\nX %d  Y %d  Width %d\nText %d  Opacity %d  Theme %d\nBackground %d  Step %d\n\nReset / Save / Cancel are dial rows\n%s",fields[field],airy_widget_names[selected],w->enabled,w->x,w->y,w->width,w->font,w->opacity,w->theme,w->background,step,message);
        label_text(v->body,text);
        label_text(v->help,"Dial: select/change | Enter: edit/confirm\nFunc: tabs | Hold Enter: cancel & close");
    } else {
        static const char *const views[]={"DETAIL 1","DETAIL 2","HISTORY 10s","HISTORY 30s","HISTORY 60s","COLLAPSED","FULL DETAIL","MULTI PANEL"};
        snprintf(text,sizeof(text),"%s  %d/7 | %s",airy_tab_names[tab],tab+1,views[page]); label_text(v->title,text);
        if(collapsed) snprintf(text,sizeof(text),"Group collapsed. Enter cycle reopens.\n%s",message);
        else airy_v3_page(tab,page==1?1:0,s,&m,now,text,sizeof(text));
        label_text(v->body,text);
        if((tab==1 || tab==3) && !collapsed && ((page>=2 && page<=4) || full)) {
            lv_obj_set_pos(v->chart,0,265*scale/2); lv_obj_set_size(v->chart,(width-24)*scale/2,(height-340)*scale/2);
            chart_update(v,&m,now); lv_obj_clear_flag(v->chart,LV_OBJ_FLAG_HIDDEN);
        }
        label_text(v->help,"Dial: tab | Enter: page/history/fold/size/multi\nFunc: edit layout | Hold Enter: close");
    }
    lv_obj_clear_flag(v->panel,LV_OBJ_FLAG_HIDDEN);
}
