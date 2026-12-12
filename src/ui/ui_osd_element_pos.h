#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "core/settings.h"

void ui_osd_element_pos_init(void);
void ui_osd_element_pos_update();
void ui_osd_element_pos_on_enter();
void ui_osd_element_pos_cancel_and_hide();
int ui_osd_element_pos_handle_input(int key);

/* AIRYFIRM V0.6.1: called once after the user confirms "Save changes" in
 * the session opened right before. Cancel and every other exit discard it.
 * Set it after ui_osd_element_pos_on_enter(), which clears it. */
typedef void (*ui_osd_element_pos_save_hook_t)(void);
void ui_osd_element_pos_set_save_hook(ui_osd_element_pos_save_hook_t hook);

#ifdef __cplusplus
}
#endif
