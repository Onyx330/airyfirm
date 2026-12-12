#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <lvgl/lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

int statusbar_init(void);
bool statusbar_is_container(const lv_obj_t *obj);
void statusbar_apply_theme(uint32_t old_fg);
void statubar_update(void);
// Swap the RF source tag for "RF: Detecting..." while the blocking Auto
// Detect source entry probes; restore the normal tag when done.
void statusbar_source_detecting(bool on);

#ifdef __cplusplus
}
#endif
