#pragma once
#include <stdint.h>
/* One choice per process boot; deterministic helper is also used by tests. */
unsigned airy_canopy_message_index(uint32_t entropy);
void airy_canopy_splash_init(void);
void airy_canopy_splash_update(void);
