/* SPDX-License-Identifier: GPL-3.0-only
 * Projection port from gehee/kestrel-gnd ui/canopy.hpp (GPL-3.0).
 * Copyright of the original projection belongs to the kestrel-gnd authors.
 */
#pragma once
#include <stdbool.h>

typedef struct { float x, y; } airy_canopy_point_t;
typedef struct { airy_canopy_point_t p[4]; } airy_canopy_quad_t;

airy_canopy_point_t airy_canopy_project_world(int width, int height, bool left,
                                              float world_x, float world_y,
                                              float scale, bool slant);
airy_canopy_point_t airy_canopy_project_design(int width, int height, bool left,
                                               float x, float y, float scale);
float airy_canopy_project_gain(int width, int height, bool left,
                               float world_x, float world_y, float scale);
float airy_canopy_project_gain_design(int width, int height, bool left,
                                      float x, float y, float scale);
airy_canopy_quad_t airy_canopy_text_quad(int width, int height, bool left,
                                         float x, float y, float bitmap_width,
                                         float text_scale, bool right_align,
                                         float scale);
airy_canopy_point_t airy_canopy_text_pixel(int width,int height,bool left,
                                           float x,float y,float px,float py,
                                           float text_width,float text_height,
                                           float scale);
