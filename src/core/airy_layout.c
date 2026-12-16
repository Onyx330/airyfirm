#include "airy_layout.h"
#include <minIni.h>
#include <stdio.h>
#include <string.h>

const char *const airy_widget_names[AIRY_WIDGETS]={"LIVE RX","VI FPS","VLQ","DLQ","ANT RAW","TEMP","LOCK","CPU","RAM","OSD packets"};
static int clamp(int v,int a,int b) { return v<a?a:v>b?b:v; }
void airy_layout_clamp(airy_widget_t *w,bool ratio43) {
    int left=ratio43?160:0, right=ratio43?1120:1280;
    w->enabled=clamp(w->enabled,0,1); w->width=clamp(w->width,160,400);
    w->font=clamp(w->font,0,2); w->opacity=clamp(w->opacity,0,255);
    w->theme=clamp(w->theme,0,5); w->background=clamp(w->background,0,1);
    w->x=clamp(w->x,left+8,right-w->width-8);
    w->y=clamp(w->y,8,720-160-8);
}
void airy_layout_default(airy_layout_t *l,int level,bool ratio43) {
    for(int i=0;i<AIRY_WIDGETS;i++) {
        l->widget[i]=(airy_widget_t){.enabled=(i==AW_VLQ || i==AW_FPS || i==AW_LOCK || (level>0 && (i==AW_TEMP || i==AW_RSSI))),
            .x=ratio43?168:24,.y=72+i*52,.width=240,.font=0,.opacity=128,.background=1};
        airy_layout_clamp(&l->widget[i],ratio43);
    }
    /* Compact defaults grouped in three short rows, not separated by unused widgets. */
    l->widget[AW_FPS].y=72; l->widget[AW_VLQ].y=112; l->widget[AW_LOCK].y=152;
}
static void key(char *out,size_t n,int level,bool ratio43) { snprintf(out,n,"layout_%d_%d",level,ratio43?1:0); }
void airy_layout_load(airy_layout_t *l,int level,bool ratio43,const char *path) {
    airy_layout_default(l,level,ratio43);
    if(level<0 || level>2 || !path) return;
    char k[24],buf[512]; key(k,sizeof(k),level,ratio43);
    if(!ini_gets("airy_v3",k,"",buf,sizeof(buf),path)) return;
    airy_layout_t candidate; const char *p=buf;
    for(int i=0;i<AIRY_WIDGETS;i++) {
        airy_widget_t *w=&candidate.widget[i]; int used=0;
        /* Width-limited decimal fields avoid conversion overflow on corrupt files. */
        if(sscanf(p,"%4d,%4d,%4d,%4d,%4d,%4d,%4d,%4d;%n",&w->enabled,&w->x,&w->y,&w->width,&w->font,&w->opacity,&w->theme,&w->background,&used)!=8 || !used) return;
        p+=used; airy_layout_clamp(w,ratio43);
    }
    if(*p) return;
    *l=candidate;
}
bool airy_layout_save(const airy_layout_t *l,int level,bool ratio43,const char *path) {
    if(!l || level<0 || level>2 || !path) return false;
    char k[24],buf[512]; size_t pos=0; key(k,sizeof(k),level,ratio43);
    for(int i=0;i<AIRY_WIDGETS;i++) {
        airy_widget_t w=l->widget[i]; airy_layout_clamp(&w,ratio43);
        int n=snprintf(buf+pos,sizeof(buf)-pos,"%d,%d,%d,%d,%d,%d,%d,%d;",w.enabled,w.x,w.y,w.width,w.font,w.opacity,w.theme,w.background);
        if(n<0 || (size_t)n>=sizeof(buf)-pos) return false;
        pos+=(size_t)n;
    }
    if(!ini_puts("airy_v3",k,buf,path)) return false;
    /* minIni backends differ in replacement semantics. Never claim a saved
     * layout until the serialized value can actually be read back. */
    char check[512];
    return ini_gets("airy_v3",k,"",check,sizeof(check),path)>0 && !strcmp(buf,check);
}
