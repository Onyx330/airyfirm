/* SPDX-License-Identifier: GPL-3.0-only
 * Derived from ui/canopy.hpp in gehee/kestrel-gnd, branch next.
 * Original project: https://github.com/gehee/kestrel-gnd
 * This module retains the original frame, slant and yaw projection math.
 */
#include "airy_canopy_projection.h"
#include <math.h>

enum { DESIGN_W = 1200, DESIGN_H = 620 };
static const float depth = 3.2f, tilt = .26f, slant_rad = .05934f;

typedef struct { float fw, fh, ux, u, lx, rx, by; } frame_t;
static frame_t frame(int width, int height, float scale) {
    frame_t f;
    f.fh = tanf(.785f / 2.f) * depth;
    f.fw = f.fh * (float)width / (float)height;
    const float target_x = f.fw - .02f;
    const float ex = target_x * depth / (cosf(tilt) * depth + target_x * sinf(tilt));
    const float mag = depth / (depth - sinf(tilt) * ex);
    f.ux = ((f.fw * 2.f) / DESIGN_W) * scale / mag;
    f.u = ((f.fh * 2.f) / DESIGN_H) * scale / mag;
    f.lx = -ex; f.rx = ex;
    f.by = (-f.fh + .02f) / mag;
    return f;
}
static airy_canopy_point_t design_world(frame_t f, bool left, float x, float y) {
    airy_canopy_point_t p;
    p.x = left ? f.lx + x * f.ux : f.rx - x * f.ux;
    p.y = f.by + (DESIGN_H - 12.f - y) * f.u;
    return p;
}
static airy_canopy_point_t project(int width, int height, bool left,
                                   float wx, float wy, float scale, bool slant) {
    const frame_t f = frame(width, height, scale);
    const airy_canopy_point_t pivot = design_world(f, left, 56.f, 502.f);
    const float angle = slant ? (left ? slant_rad : -slant_rad) : 0.f;
    const float dx = wx - pivot.x, dy = wy - pivot.y;
    const float sx = pivot.x + dx * cosf(angle) - dy * sinf(angle);
    const float sy = pivot.y + dx * sinf(angle) + dy * cosf(angle);
    const float yaw = left ? tilt : -tilt;
    const float mag = depth / (depth + sx * sinf(yaw));
    return (airy_canopy_point_t){
        width * (.5f + sx * cosf(yaw) * mag / (2.f * f.fw)),
        height * (.5f - sy * mag / (2.f * f.fh))};
}
airy_canopy_point_t airy_canopy_project_world(int width, int height, bool left,
                                              float wx, float wy, float scale, bool slant) {
    return project(width,height,left,wx,wy,scale,slant);
}
airy_canopy_point_t airy_canopy_project_design(int width, int height, bool left,
                                               float x, float y, float scale) {
    const frame_t f = frame(width,height,scale);
    const airy_canopy_point_t p = design_world(f,left,x,y);
    return project(width,height,left,p.x,p.y,scale,true);
}
float airy_canopy_project_gain(int width, int height, bool left,
                               float wx, float wy, float scale) {
    const frame_t f = frame(width,height,scale);
    const airy_canopy_point_t pivot = design_world(f,left,56.f,502.f);
    const float dx=wx-pivot.x,dy=wy-pivot.y;
    const float a=left?slant_rad:-slant_rad;
    const float sx=pivot.x+dx*cosf(a)-dy*sinf(a);
    return depth/(depth+sx*sinf(left?tilt:-tilt));
}
float airy_canopy_project_gain_design(int width,int height,bool left,
                                      float x,float y,float scale) {
    airy_canopy_point_t p=design_world(frame(width,height,scale),left,x,y);
    return airy_canopy_project_gain(width,height,left,p.x,p.y,scale);
}
airy_canopy_quad_t airy_canopy_text_quad(int width, int height, bool left,
                                         float x, float y, float bitmap_width,
                                         float text_scale, bool right_align,
                                         float scale) {
    const frame_t f=frame(width,height,scale);
    airy_canopy_point_t p=design_world(f,left,x,y);
    const float advance=bitmap_width*text_scale/64.f;
    if(right_align) p.x-=advance;
    airy_canopy_quad_t q;
    q.p[0]=project(width,height,left,p.x,p.y+text_scale,scale,true);
    q.p[1]=project(width,height,left,p.x+advance,p.y+text_scale,scale,true);
    q.p[2]=project(width,height,left,p.x+advance,p.y,scale,true);
    q.p[3]=project(width,height,left,p.x,p.y,scale,true);
    return q;
}
airy_canopy_point_t airy_canopy_text_pixel(int width,int height,bool left,
                                           float x,float y,float px,float py,
                                           float text_width,float text_height,
                                           float scale) {
    const frame_t f=frame(width,height,scale);
    airy_canopy_point_t p=design_world(f,left,x,y);
    const float world_per_px=2.f*f.fw/(float)width;
    if(!left) p.x-=text_width*world_per_px;
    return project(width,height,left,p.x+px*world_per_px,
                   p.y+(text_height-py)*world_per_px,scale,true);
}
