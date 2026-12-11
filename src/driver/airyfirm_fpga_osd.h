#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef int (*airyfirm_fpga_write_fn)(uint8_t slave, uint8_t reg,
                                      uint8_t value, void *context);

/* One register write. The callback is the real I2C bus in firmware and a
 * capture sink in host tests. This does not describe the register bit meaning. */
int airyfirm_fpga_osd_write(bool enabled, airyfirm_fpga_write_fn write,
                            void *context);
