/* SPDX-License-Identifier: GPL-3.0-only
 * AIRYFIRM rendering of kestrel-gnd Canopy projected text geometry.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <lvgl/lvgl.h>

typedef struct {
    lv_obj_t *canvas;
    uint8_t *pixels;
    int width,height;
    char text[128];
    int anchor_x,anchor_y,dx,dy,sw,sh,opacity;
} airy_canopy_text_t;

void airy_canopy_text_render(airy_canopy_text_t *r,lv_obj_t *parent,
                             lv_obj_t *source,int sw,int sh,bool left,
                             float x,float y,int dx,int dy,uint8_t opacity);
