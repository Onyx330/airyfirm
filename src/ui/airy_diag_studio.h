#pragma once
#include <stdbool.h>
#include <lvgl/lvgl.h>
#include "core/airy_diag.h"
#include "core/airy_canopy_layout.h"
enum { AV3_UP, AV3_DOWN, AV3_CLICK, AV3_BACK, AV3_FUNC };
void airy_studio_init(lv_obj_t *hd,lv_obj_t *fhd);
void airy_studio_open(void);
void airy_studio_open_canopy(void);
bool airy_studio_canopy_active(void);
const airy_canopy_layout_t *airy_studio_canopy_layout(bool ratio43);
bool airy_studio_active(void);
/* Called before normal input routing; obtains lvgl_mutex itself. */
bool airy_studio_input(int key);
/* hide/built_for: Betaflight cells blanked by the Canopy (airy_fc_mask.h), or NULL. */
void airy_studio_update(const airy_diag_snapshot_t *s,int fhd,const uint8_t *hide,const uint16_t *built_for);
void airy_studio_replace(void); /* corner or detail changed: place the live panel again */
void airy_studio_hide(void);
