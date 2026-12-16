#pragma once
#include <stdbool.h>
#include "airy_layout.h"

typedef struct { airy_widget_t panel[2]; } airy_canopy_layout_t;
void airy_canopy_layout_default(airy_canopy_layout_t *l, bool ratio43);
void airy_canopy_layout_clamp(airy_widget_t *w);
void airy_canopy_layout_load(airy_canopy_layout_t *l, bool ratio43, const char *path);
bool airy_canopy_layout_save(const airy_canopy_layout_t *l, bool ratio43, const char *path);
