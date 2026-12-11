#include "airyfirm_fpga_osd.h"

#include "i2c.h"

int airyfirm_fpga_osd_write(bool enabled, airyfirm_fpga_write_fn write,
                            void *context) {
    if (write == 0)
        return -1;
    return write(ADDR_FPGA, 0x84, enabled ? 0x11 : 0x01, context);
}
