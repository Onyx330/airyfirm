#pragma once
#include <stdbool.h>
#define AIRY_WIDGETS 10
enum { AW_RX, AW_FPS, AW_VLQ, AW_DLQ, AW_RSSI, AW_TEMP, AW_LOCK, AW_CPU, AW_RAM, AW_OSD };
typedef struct { int enabled,x,y,width,font,opacity,theme,background; } airy_widget_t;
typedef struct { airy_widget_t widget[AIRY_WIDGETS]; } airy_layout_t;
extern const char *const airy_widget_names[AIRY_WIDGETS];
void airy_layout_default(airy_layout_t *l,int level,bool ratio43);
void airy_layout_clamp(airy_widget_t *w,bool ratio43);
void airy_layout_load(airy_layout_t *l,int level,bool ratio43,const char *path);
bool airy_layout_save(const airy_layout_t *l,int level,bool ratio43,const char *path);
