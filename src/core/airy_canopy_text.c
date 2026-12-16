/* SPDX-License-Identifier: GPL-3.0-only
 * Bitmap rasterization for the GPL-3.0 Canopy text projection.
 * Source geometry: https://github.com/gehee/kestrel-gnd/blob/next/ui/canopy.hpp
 */
#include "airy_canopy_text.h"
#include "airy_canopy_projection.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SRC_W=512, SRC_H=64 };

static float mask_at(const uint8_t *mask,int w,int h,int x,int y) {
    return x>=0&&y>=0&&x<w&&y<h?mask[y*SRC_W+x]:0.f;
}

static void glyph_mask(uint8_t *mask,int width,int height,const char *text,
                       const lv_font_t *font) {
    uint32_t at=0;
    int pen=0;
    while(text[at] && pen<width) {
        uint32_t code=_lv_txt_encoded_next(text,&at);
        uint32_t next_at=at;
        uint32_t next=text[at]?_lv_txt_encoded_next(text,&next_at):0;
        lv_font_glyph_dsc_t g;
        if(!lv_font_get_glyph_dsc(font,&g,code,next)) continue;
        const uint8_t *bmp=lv_font_get_glyph_bitmap(g.resolved_font,code);
        if(bmp && g.box_w && g.box_h &&
           (g.bpp==1||g.bpp==2||g.bpp==4||g.bpp==8)) {
            int gy=font->line_height-font->base_line-g.box_h-g.ofs_y;
            unsigned maxval=(1u<<g.bpp)-1u;
            for(int yy=0;yy<g.box_h;yy++) for(int xx=0;xx<g.box_w;xx++) {
                int tx=pen+g.ofs_x+xx,ty=gy+yy;
                if(tx<0||tx>=width||ty<0||ty>=height) continue;
                unsigned bit=((unsigned)yy*g.box_w+xx)*g.bpp;
                unsigned value=(bmp[bit>>3]>>(8-g.bpp-(bit&7)))&maxval;
                unsigned alpha=value*255u/maxval;
                if(alpha>mask[ty*SRC_W+tx]) mask[ty*SRC_W+tx]=(uint8_t)alpha;
            }
        }
        pen+=g.adv_w;
    }
}

void airy_canopy_text_render(airy_canopy_text_t *r,lv_obj_t *parent,
                             lv_obj_t *source,int sw,int sh,bool left,
                             float x,float y,int dx,int dy,uint8_t opacity) {
    if(!r||!source||sw<=0||sh<=0) return;
    const char *text=lv_label_get_text(source);
    const lv_font_t *font=lv_obj_get_style_text_font(source,LV_PART_MAIN);
    if(!text||!font) return;
    if(!r->canvas) {
        r->canvas=lv_canvas_create(parent);
        lv_obj_set_style_bg_opa(r->canvas,LV_OPA_TRANSP,0);
        lv_obj_clear_flag(r->canvas,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    }
    lv_obj_add_flag(source,LV_OBJ_FLAG_HIDDEN);
    if(!*text) { lv_obj_add_flag(r->canvas,LV_OBJ_FLAG_HIDDEN); return; }
    lv_obj_clear_flag(r->canvas,LV_OBJ_FLAG_HIDDEN);
    const int tw=lv_txt_get_width(text,strlen(text),font,0,LV_TEXT_FLAG_NONE);
    const int th=font->line_height;
    if(tw<1||tw>SRC_W||th<1||th>SRC_H) {
        lv_obj_add_flag(r->canvas,LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const int ax=(int)(x*100.f+.5f),ay=(int)(y*100.f+.5f);
    if(!strcmp(r->text,text)&&r->anchor_x==ax&&r->anchor_y==ay&&
       r->dx==dx&&r->dy==dy&&r->sw==sw&&r->sh==sh&&r->opacity==opacity) return;
    airy_canopy_point_t c[4]={
        airy_canopy_text_pixel(sw,sh,left,x,y,0,0,tw,th,1.f),
        airy_canopy_text_pixel(sw,sh,left,x,y,tw,0,tw,th,1.f),
        airy_canopy_text_pixel(sw,sh,left,x,y,tw,th,tw,th,1.f),
        airy_canopy_text_pixel(sw,sh,left,x,y,0,th,tw,th,1.f)};
    float minx=c[0].x,maxx=c[0].x,miny=c[0].y,maxy=c[0].y;
    for(int i=1;i<4;i++) {
        if(c[i].x<minx)minx=c[i].x; if(c[i].x>maxx)maxx=c[i].x;
        if(c[i].y<miny)miny=c[i].y; if(c[i].y>maxy)maxy=c[i].y;
    }
    int left_px=(int)floorf(minx)-2,top_px=(int)floorf(miny)-2;
    int w=(int)ceilf(maxx)-left_px+3,h=(int)ceilf(maxy)-top_px+3;
    if(w<1||h<1||w>700||h>140) {
        lv_obj_add_flag(r->canvas,LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if(w!=r->width||h!=r->height||!r->pixels) {
        uint8_t *fresh=lv_mem_alloc((size_t)w*h*LV_IMG_PX_SIZE_ALPHA_BYTE);
        if(!fresh) {
            lv_obj_add_flag(r->canvas,LV_OBJ_FLAG_HIDDEN);
            return;
        }
        lv_canvas_set_buffer(r->canvas,fresh,w,h,LV_IMG_CF_TRUE_COLOR_ALPHA);
        if(r->pixels) lv_mem_free(r->pixels);
        r->pixels=fresh; r->width=w; r->height=h;
    }
    memset(r->pixels,0,(size_t)w*h*LV_IMG_PX_SIZE_ALPHA_BYTE);
    uint8_t mask[SRC_W*SRC_H]={0};
    glyph_mask(mask,tw,th,text,font);
    lv_img_dsc_t *img=lv_canvas_get_img(r->canvas);
    lv_color_t color=lv_obj_get_style_text_color(source,LV_PART_MAIN);
    /* Exact inverse homography of the projected text quad. Sampling the
     * destination once removes the pale four-pixel fringe left by splatting. */
    float dx1=c[1].x-c[2].x,dy1=c[1].y-c[2].y;
    float dx2=c[3].x-c[2].x,dy2=c[3].y-c[2].y;
    float dx3=c[0].x-c[1].x+c[2].x-c[3].x;
    float dy3=c[0].y-c[1].y+c[2].y-c[3].y;
    float det=dx1*dy2-dx2*dy1;
    if(fabsf(det)<.0001f) return;
    float g=(dx3*dy2-dx2*dy3)/det;
    float k=(dx1*dy3-dx3*dy1)/det;
    float a=c[1].x-c[0].x+g*c[1].x;
    float b=c[3].x-c[0].x+k*c[3].x;
    float d=c[1].y-c[0].y+g*c[1].y;
    float e=c[3].y-c[0].y+k*c[3].y;
    for(int py=0;py<h;py++) for(int px=0;px<w;px++) {
        float screen_x=left_px+px+.5f,screen_y=top_px+py+.5f;
        float A=a-screen_x*g,B=b-screen_x*k,C=screen_x-c[0].x;
        float D=d-screen_y*g,E=e-screen_y*k,F=screen_y-c[0].y;
        float denom=A*E-B*D;
        if(fabsf(denom)<.0001f) continue;
        float u=(C*E-B*F)/denom,v=(A*F-C*D)/denom;
        if(u<0.f||u>1.f||v<0.f||v>1.f) continue;
        float sx=u*tw-.5f,sy=v*th-.5f;
        int ix=(int)floorf(sx),iy=(int)floorf(sy);
        float fx=sx-ix,fy=sy-iy;
        float alpha=mask_at(mask,tw,th,ix,iy)*(1.f-fx)*(1.f-fy)+
                    mask_at(mask,tw,th,ix+1,iy)*fx*(1.f-fy)+
                    mask_at(mask,tw,th,ix,iy+1)*(1.f-fx)*fy+
                    mask_at(mask,tw,th,ix+1,iy+1)*fx*fy;
        int opa=(int)(alpha*opacity/255.f+.5f);
        if(opa<2) continue;
        lv_img_buf_set_px_color(img,px,py,color);
        lv_img_buf_set_px_alpha(img,px,py,(lv_opa_t)opa);
    }
    lv_obj_set_pos(r->canvas,left_px+dx,top_px+dy);
    lv_obj_invalidate(r->canvas);
    snprintf(r->text,sizeof(r->text),"%s",text);
    r->anchor_x=ax;r->anchor_y=ay;r->dx=dx;r->dy=dy;
    r->sw=sw;r->sh=sh;r->opacity=opacity;
}
