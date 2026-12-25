#include "airy_diag_studio.h"
#include "core/airy_metrics.h"
#include "core/airy_canopy_layout.h"
#include "core/airy_v3_format.h"
#include "core/airy_fc_mask.h"
#include "core/airy_diag_overlay.h"
#include "core/settings.h"
#include "core/app_state.h"
#include "core/osd.h"
#include "core/common.hh"
#include "ui/page_common.h"
#include "ui/ui_porting.h"
#include "ui/airy_canopy_view.h"
#include "ui/airy_theme.h"
#include <log/log.h>
#include <minIni.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>

/* Diagnostics V3: a panel of seven pages in one of the picture's four corners,
 * read only beside the flight (Live Diagnostics), or with the dial (OSD >
 * Diagnostics Pages). The Canopy's editor uses the same panel. */
typedef struct {
    lv_obj_t *panel,*title,*body,*help,*chart;
    lv_chart_series_t *series[4];
    /* The fitted panel: which view it was fitted for, and the inner width and
     * body height reached so far in that view. */
    int key,w,h;
} studio_layer_t;
static studio_layer_t layers[2];
static airy_canopy_layout_t canopy_saved[2],canopy_draft;
static bool active,adjusting,canopy_mode;
static int ratio,tab,view,field,selected,window=10,step=4;
static int live_tab;          /* the page the live (read-only) panel shows: the last one opened */
static bool placed[2];
static int placed_x[2],placed_y[2];
static const char *message="";
enum { F_PANEL,F_VISIBLE,F_X,F_Y,F_WIDTH,F_TEXT,F_OPACITY,F_GROUND,F_STEP,F_RESET,F_SAVE,F_CANCEL,NFIELDS };
static const char *const fields[NFIELDS]={"Widget","Visible","X","Y","Width","Text size","Opacity","Background","Step","Reset layout","Save","Cancel"};
/* The views of a page: Enter goes to the next. The history is there where a
 * chart has something to draw. */
enum { V_DETAIL1,V_DETAIL2,V_FULL,V_HIST10,V_HIST30,V_HIST60,NVIEWS };
static const char *const views[NVIEWS]={"DETAIL 1","DETAIL 2","FULL DETAIL","HISTORY 10s","HISTORY 30s","HISTORY 60s"};
static bool has_chart(int t) { return t==1 || t==3; }

static void label_text(lv_obj_t *o,const char *s) { if(strcmp(lv_label_get_text(o),s)) lv_label_set_text(o,s); }
static const lv_font_t *font(int scale,int fhd) {
    if(fhd) return scale==0?&lv_font_montserrat_24:scale==1?&lv_font_montserrat_30:&lv_font_montserrat_36;
    return scale==0?&lv_font_montserrat_16:scale==1?&lv_font_montserrat_20:&lv_font_montserrat_24;
}
/* LVGL restyles and redraws on every one of these calls, also when nothing
 * changes. The panel is refreshed several times a second: only pass changes on. */
static void show(lv_obj_t *o,bool on) {
    if(on==!lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)) return;
    if(on) lv_obj_clear_flag(o,LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);
}
static void place(lv_obj_t *o,int x,int y,int w,int h) { /* h<0: as tall as its content */
    if(lv_obj_get_style_x(o,0)!=x) lv_obj_set_x(o,x);
    if(lv_obj_get_style_y(o,0)!=y) lv_obj_set_y(o,y);
    if(lv_obj_get_style_width(o,0)!=w) lv_obj_set_width(o,w);
    if(h>=0 && lv_obj_get_style_height(o,0)!=h) lv_obj_set_height(o,h);
}
static void set_font(lv_obj_t *o,const lv_font_t *f) {
    if(lv_obj_get_style_text_font(o,0)!=f) lv_obj_set_style_text_font(o,f,0);
}
static lv_point_t text_size(lv_obj_t *o,int max) {
    lv_point_t p={0,0}; const char *t=lv_label_get_text(o);
    if(t[0]) lv_txt_get_size(&p,t,lv_obj_get_style_text_font(o,0),lv_obj_get_style_text_letter_space(o,0),
                             lv_obj_get_style_text_line_space(o,0),max,LV_TEXT_FLAG_NONE);
    return p;
}
/* The panel is exactly as large as what the view shows. Within one view it only
 * grows, so a figure gaining or losing a digit does not make it jump; another
 * view starts from its own size. The chosen corner stays put (airy_diag_place).
 * Sizes are for 1280x720, x1.5 on 1080p. */
#define PANEL_PAD 6
static void panel_size(studio_layer_t *v,int fhd,int key,bool large,int chart_h,int *out_w,int *out_h) {
    const int k=fhd?3:2, gap=4*k/2, edge=PANEL_PAD*k/2+1, max=(large?700:470)*k/2;
    if(v->key!=key) { v->key=key; v->w=v->h=0; }
    set_font(v->title,font(0,fhd)); set_font(v->help,font(0,fhd)); set_font(v->body,font(large?1:0,fhd));
    const lv_point_t t=text_size(v->title,max), b=text_size(v->body,max), h=text_size(v->help,max);
    int w=t.x>b.x?t.x:b.x;
    if(h.x>w) w=h.x;
    if(chart_h && w<(large?640:340)*k/2) w=(large?640:340)*k/2;
    w=(w+8)/8*8; /* never exactly the text: a rounding would wrap it */
    if(w>v->w) v->w=w;
    if(b.y>v->h) v->h=b.y;
    int y=0;
    place(v->title,0,y,v->w,-1); y+=t.y+gap;
    if(b.y) { place(v->body,0,y,v->w,-1); y+=v->h+gap; }
    if(chart_h) { place(v->chart,0,y,v->w,chart_h*k/2); y+=chart_h*k/2+gap; }
    show(v->body,b.y>0); show(v->chart,chart_h>0);
    show(v->help,h.y>0);
    if(h.y) { place(v->help,0,y,v->w,-1); y+=h.y; } else y-=gap;
    *out_w=v->w+2*edge; *out_h=y+2*edge;
}
static void panel_at(studio_layer_t *v,int key,int x,int y,int w,int h) {
    place(v->panel,x,y,w,h);
    show(v->panel,true);
#ifdef EMULATOR_BUILD
    static int seen[5]; /* tests read where the panel went, and how often it moved */
    const int is[5]={key,x,y,w,h};
    if(memcmp(seen,is,sizeof(seen))) {
        LOGI("AIRY V3 panel key=%d x=%d y=%d w=%d h=%d title='%s'",key,x,y,w,h,lv_label_get_text(v->title));
        memcpy(seen,is,sizeof(seen));
    }
#endif
    (void)key;
}
/* The Canopy's editor lays the same objects out by itself. */
static void panel_reset(void) {
    for(int i=0;i<2;i++) if(layers[i].panel) {
        layers[i].key=-1;
        set_font(layers[i].body,font(0,i));
        show(layers[i].body,true); show(layers[i].help,true);
    }
}
void airy_studio_replace(void) { placed[0]=placed[1]=false; }
void airy_studio_init(lv_obj_t *hd,lv_obj_t *fhd) {
    for(int r=0;r<2;r++) airy_canopy_layout_load(&canopy_saved[r],r,SETTING_INI);
    lv_obj_t *parent[]={hd,fhd};
    for(int i=0;i<2;i++) {
        if(!parent[i]) continue;
        studio_layer_t *v=&layers[i];
        v->panel=lv_obj_create(parent[i]);
        /* Opaque 30,30,30: the goggle has no alpha, its key is 127,127,127, and
         * the 16 steps from here to white text pass it at 120 and 135. At the
         * former 70 % black one of them was the key: holes in the letters. */
        lv_obj_set_style_bg_color(v->panel,lv_color_make(30,30,30),0);
        lv_obj_set_style_bg_opa(v->panel,LV_OPA_COVER,0);
        lv_obj_set_style_pad_all(v->panel,PANEL_PAD*(i?3:2)/2,0);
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
        /* The theme draws it on white, which glares over the picture. */
        lv_obj_set_style_bg_opa(v->chart,LV_OPA_TRANSP,0);
        lv_obj_set_style_border_color(v->chart,lv_color_hex(0x606060),0);
        lv_obj_set_style_line_color(v->chart,lv_color_hex(0x404040),0);
        uint32_t colors[]={0x70CFFF,0xFFD060,0x70FF90,0xF080FF};
        for(int j=0;j<4;j++) v->series[j]=lv_chart_add_series(v->chart,lv_color_hex(colors[j]),LV_CHART_AXIS_PRIMARY_Y);
        lv_obj_add_flag(v->panel,LV_OBJ_FLAG_HIDDEN);
        v->key=-1;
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
        show(layers[i].panel,false);
    }
}
void airy_studio_open(void) {
    canopy_mode=false;
    active=true; tab=live_tab; view=V_DETAIL1; message="";
    panel_reset();
    airy_diag_overlay_invalidate();
}
void airy_studio_open_canopy(void) {
    ratio=airy_canopy_ratio43();
    canopy_draft=canopy_saved[ratio];
    canopy_mode=true; active=true; adjusting=false;
    field=selected=0; step=4; message="";
    panel_reset();
    airy_diag_overlay_invalidate();
}
static void adjust(int d) {
    airy_widget_t *w=&canopy_draft.panel[selected];
    switch(field) {
    case F_PANEL: selected=1-selected; break;
    case F_VISIBLE: w->enabled=!w->enabled; break;
    case F_X: w->x+=d*step; break;
    case F_Y: w->y+=d*step; break;
    case F_WIDTH: w->width+=d*8; break;
    case F_TEXT: w->font+=d; break;
    case F_OPACITY: w->opacity+=d*16; break;
    case F_GROUND: w->background=!w->background; break;
    case F_STEP: step=step==4?20:4; break;
    }
    airy_canopy_layout_clamp(w);
}
static void canopy_input(int key) {
    if(key==AV3_FUNC) { adjusting=false; message=""; }
    else if(key==AV3_CLICK) {
        if(field==F_RESET) { airy_canopy_layout_default(&canopy_draft,ratio); message="Defaults staged; Save to keep"; }
        else if(field==F_SAVE) {
            if(airy_canopy_layout_save(&canopy_draft,ratio,SETTING_INI)) {
                canopy_saved[ratio]=canopy_draft; message="Saved"; active=false; canopy_mode=false;
            } else message="Save failed; previous layout retained";
        } else if(field==F_CANCEL) { canopy_draft=canopy_saved[ratio]; active=false; canopy_mode=false; }
        else adjusting=!adjusting;
    } else if(key==AV3_UP || key==AV3_DOWN) {
        const int d=key==AV3_UP?-1:1;
        if(adjusting) adjust(d); else field=(field+d+NFIELDS)%NFIELDS;
    }
}
bool airy_studio_input(int key) {
    pthread_mutex_lock(&lvgl_mutex);
    if(!active || g_app_state!=APP_STATE_VIDEO) { pthread_mutex_unlock(&lvgl_mutex); return false; }
    if(key==AV3_BACK) {
        if(!canopy_mode) live_tab=tab;
        active=false; canopy_mode=false; airy_studio_hide(); airy_diag_overlay_invalidate();
    } else if(canopy_mode) canopy_input(key);
    else if(key==AV3_UP) { tab=(tab+AIRY_TABS-1)%AIRY_TABS; view=V_DETAIL1; }
    else if(key==AV3_DOWN) { tab=(tab+1)%AIRY_TABS; view=V_DETAIL1; }
    else if(key==AV3_CLICK) {
        view=(view+1)%(has_chart(tab)?NVIEWS:V_FULL+1);
        window=view==V_HIST30?30:view==V_HIST60?60:10;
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
/* Only the lines that say something now. */
static void keep_known(char *text) {
    char *out=text;
    for(char *p=text;*p;) {
        char *e=strchr(p,'\n'); const size_t n=e?(size_t)(e-p):strlen(p);
        char line[128]; snprintf(line,sizeof(line),"%.*s",(int)(n<sizeof(line)-1?n:sizeof(line)-1),p);
        const bool known=n && !strstr(line,"N/A") && !strstr(line,"Waiting") && !strstr(line,"STALE");
        char *next=e?e+1:p+n;
        if(known) { memmove(out,p,n); out+=n; *out++='\n'; }
        p=next;
    }
    if(out>text) out--;
    *out=0;
}
/* Live Diagnostics: the V3 panel, read only. The dial stays the channel's. In
 * the user's corner, moved or shortened when Betaflight's OSD is there, and
 * hidden when nothing fits: it never covers the flight controller's glyphs.
 * Compact: the values known now. Standard: the whole page. Advanced: both. */
static void live_panel(studio_layer_t *v,int fhd,const airy_diag_snapshot_t *s,const airy_metrics_t *m,uint64_t now,
                       const airy_fc_grid_t *grid,bool narrow) {
    static uint64_t cap_until[2]; static int cap[2];
    const int k=fhd?3:2; char text[1536],title[48];
    snprintf(title,sizeof(title),"V3 | %s  %d/7",airy_tab_names[live_tab],live_tab+1);
    label_text(v->title,title); label_text(v->help,"");
    int lvl=g_setting.airy.diag_level;
    if(now<cap_until[fhd] && cap[fhd]<lvl) lvl=cap[fhd]; /* a blinking message must not switch the detail */
    for(;;lvl--) {
        airy_v3_page(live_tab,0,s,m,now,text,sizeof(text));
        if(lvl>=AIRY_DIAG_ADVANCED) {
            const size_t n=strlen(text);
            if(n && text[n-1]!='\n' && n+1<sizeof(text)) strcat(text,"\n");
            airy_v3_page(live_tab,1,s,m,now,text+strlen(text),sizeof(text)-strlen(text));
        }
        if(lvl<=AIRY_DIAG_COMPACT) keep_known(text);
        for(size_t n=strlen(text);n && text[n-1]=='\n';) text[--n]=0;
        if(!text[0]) snprintf(text,sizeof(text),"Waiting for data");
        label_text(v->body,text);
        const int key=200+(live_tab*4+lvl)*2+narrow; int w,h,x,y;
        panel_size(v,fhd,key,false,0,&w,&h);
        const airy_place_t at=airy_diag_place(g_setting.airy.diag_pos,1280*k/2,720*k/2,narrow,w,h,grid,
                                              placed[fhd],placed_x[fhd],placed_y[fhd],&x,&y);
        if(at!=AIRY_PLACE_NONE) {
            placed[fhd]=true; placed_x[fhd]=x; placed_y[fhd]=y;
            panel_at(v,key,x,y,w,h);
            if(lvl<(int)g_setting.airy.diag_level && now>=cap_until[fhd]) { cap[fhd]=lvl; cap_until[fhd]=now+5000; }
            return;
        }
        if(lvl<=AIRY_DIAG_COMPACT) break;
    }
    placed[fhd]=false;
    show(v->panel,false);
}
/* The same panel with the dial, in the same corner: it was asked for, so it is
 * never shortened; it keeps clear of Betaflight's OSD where that is possible. */
static void dial_panel(studio_layer_t *v,int fhd,const airy_diag_snapshot_t *s,const airy_metrics_t *m,uint64_t now,
                       const airy_fc_grid_t *grid,bool narrow) {
    const int k=fhd?3:2; char text[1536];
    static int last_key[2]={-1,-1};
    snprintf(text,sizeof(text),"%s  %d/7 | %s",airy_tab_names[tab],tab+1,views[view]); label_text(v->title,text);
    airy_v3_page(tab,view==V_DETAIL2?1:0,s,m,now,text,sizeof(text));
    for(size_t n=strlen(text);n && text[n-1]=='\n';) text[--n]=0; /* no empty last row */
    label_text(v->body,text);
    label_text(v->help,"Dial: page | Enter: next view\nHold Enter: close");
    const bool chart=has_chart(tab) && view>=V_FULL; const int key=(tab*8+view)*2+narrow; int w,h,x,y;
    panel_size(v,fhd,key,view==V_FULL,!chart?0:view==V_FULL?180:80,&w,&h);
    if(last_key[fhd]!=key) { last_key[fhd]=key; placed[fhd]=false; } /* another view starts in the corner */
    if(airy_diag_place(g_setting.airy.diag_pos,1280*k/2,720*k/2,narrow,w,h,grid,placed[fhd],placed_x[fhd],placed_y[fhd],&x,&y)!=AIRY_PLACE_NONE) {
        placed[fhd]=true; placed_x[fhd]=x; placed_y[fhd]=y;
    } else placed[fhd]=false;
    panel_at(v,key,x,y,w,h);
    if(chart) chart_update(v,m,now);
}
void airy_studio_update(const airy_diag_snapshot_t *s,int fhd,const uint8_t *hide,const uint16_t *built_for) {
    for(int i=0;i<2;i++) if(i!=fhd && layers[i].panel) {
        show(layers[i].panel,false);
    }
    if(!layers[fhd].panel) return;
    if(canopy_mode) {
        studio_layer_t *v=&layers[fhd]; int scale=fhd?3:2;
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
    /* Sticky facts, not the freshness-checked copy below: the panel must not
     * move when a report is late. */
    const bool narrow=g_setting.osd.embedded_mode==EMBEDDED_4x3 ||
                      (s->source==AIRY_SRC_HDZERO && s->cam_reported && s->cam_43);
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
    studio_layer_t *v=&layers[fhd];
    static uint16_t cells[4096];
    airy_fc_grid_t grid;
    osd_fc_grid_snapshot(fhd,cells,&grid.rows,&grid.cols,&grid.cell_w,&grid.cell_h,&grid.off_x,&grid.off_y);
    grid.cells=cells;
    if(hide) for(int i=0;i<grid.rows*grid.cols;i++) if(airy_fc_cell_hidden(hide[i],built_for[i],cells[i])) cells[i]=0x20;
    /* The wings are taken too. */
    for(int side=0;side<2;side++) {
        int wx,wy,ww,wh; const uint32_t *px;
        if(grid.cell_w<=0 || grid.cell_h<=0 || !airy_canopy_view_wing(fhd,side==0,&wx,&wy,&ww,&wh,&px)) continue;
        for(int row=0;row<grid.rows;row++) for(int col=0;col<grid.cols;col++) {
            const int cx=grid.off_x+col*grid.cell_w, cy=grid.off_y+row*grid.cell_h;
            if(cx+grid.cell_w>wx && cx<wx+ww && cy+grid.cell_h>wy && cy<wy+wh) cells[row*grid.cols+col]='#';
        }
    }
    if(active) dial_panel(v,fhd,s,&m,now,&grid,narrow);
    else live_panel(v,fhd,s,&m,now,&grid,narrow);
}
