#pragma once
#include <stdbool.h>
#include "airy_layout.h"

typedef struct { airy_widget_t panel[2]; } airy_canopy_layout_t;
void airy_canopy_layout_default(airy_canopy_layout_t *l, bool ratio43);
void airy_canopy_layout_clamp(airy_widget_t *w);
void airy_canopy_layout_load(airy_canopy_layout_t *l, bool ratio43, const char *path);
bool airy_canopy_layout_save(const airy_canopy_layout_t *l, bool ratio43, const char *path);
/* Whether the wings go on the centred 4:3 area: by choice (the default), and
 * always under a 4:3 picture, so they never reach its black bars. */
bool airy_canopy_layout_43(bool choice_43, bool picture_known, bool picture_43);
