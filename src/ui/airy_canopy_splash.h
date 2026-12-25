#pragma once
#include <stdbool.h>
#include <stdint.h>
/* One choice per process boot; deterministic helper is also used by tests. */
unsigned airy_canopy_message_index(uint32_t entropy);
void airy_canopy_splash_init(void);
void airy_canopy_splash_update(void);
/* The user acts (dial or a button): the boot screen goes at once. True when it
 * was on screen. Call with lvgl_mutex held. */
bool airy_canopy_splash_dismiss(void);
/* It covers the picture (not once it is going). */
bool airy_canopy_splash_covers(void);
