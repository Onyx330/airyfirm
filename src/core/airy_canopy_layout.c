#include "airy_canopy_layout.h"
#include <minIni.h>
#include <stdio.h>
#include <string.h>

static int clamp(int v,int lo,int hi) { return v<lo?lo:v>hi?hi:v; }
void airy_canopy_layout_clamp(airy_widget_t *w) {
    w->enabled=clamp(w->enabled,0,1);
    w->width=clamp(w->width,260,400);
    w->font=clamp(w->font,0,2);
    w->opacity=clamp(w->opacity,32,255);
    w->background=clamp(w->background,0,1);
    w->x=clamp(w->x,8,1280-w->width-8);
    w->y=clamp(w->y,8,512);
}

bool airy_canopy_layout_43(bool choice_43, bool picture_known, bool picture_43) {
    return choice_43 || (picture_known && picture_43);
}

void airy_canopy_layout_default(airy_canopy_layout_t *l, bool ratio43) {
    if (!l) return;
    (void)ratio43;
    l->panel[0]=(airy_widget_t){1,12,510,296,0,255,0,0};
    l->panel[1]=(airy_widget_t){1,918,500,350,0,255,0,0};
    for(int i=0;i<2;i++) airy_canopy_layout_clamp(&l->panel[i]);
}

void airy_canopy_layout_load(airy_canopy_layout_t *l, bool ratio43, const char *path) {
    airy_canopy_layout_default(l,ratio43);
    if(!l || !path) return;
    char buf[160];
    if(!ini_gets("airy_canopy",ratio43?"layout_43":"layout_169","",buf,sizeof(buf),path)) return;
    airy_canopy_layout_t candidate;
    const char *p=buf;
    for(int i=0;i<2;i++) {
        airy_widget_t *w=&candidate.panel[i]; int used=0;
        if(sscanf(p,"%4d,%4d,%4d,%4d,%4d,%4d,%4d,%4d;%n",
                  &w->enabled,&w->x,&w->y,&w->width,&w->font,&w->opacity,
                  &w->theme,&w->background,&used)!=8 || !used) return;
        p+=used; airy_canopy_layout_clamp(w);
    }
    if(*p) return;
    *l=candidate;
}

bool airy_canopy_layout_save(const airy_canopy_layout_t *l, bool ratio43, const char *path) {
    if(!l || !path) return false;
    char buf[160],check[160]; size_t pos=0;
    for(int i=0;i<2;i++) {
        airy_widget_t w=l->panel[i]; airy_canopy_layout_clamp(&w);
        int n=snprintf(buf+pos,sizeof(buf)-pos,"%d,%d,%d,%d,%d,%d,%d,%d;",
            w.enabled,w.x,w.y,w.width,w.font,w.opacity,w.theme,w.background);
        if(n<0 || (size_t)n>=sizeof(buf)-pos) return false;
        pos+=(size_t)n;
    }
    const char *key=ratio43?"layout_43":"layout_169";
    if(!ini_puts("airy_canopy",key,buf,path)) return false;
    return ini_gets("airy_canopy",key,"",check,sizeof(check),path)>0 && !strcmp(buf,check);
}
