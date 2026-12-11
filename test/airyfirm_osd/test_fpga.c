#include <assert.h>
#include <stdint.h>

#include "../../src/driver/airyfirm_fpga_osd.h"

typedef struct {
    int calls;
    uint8_t slave, reg, value;
    int result;
} mock_bus_t;

static int mock_write(uint8_t slave, uint8_t reg, uint8_t value, void *context) {
    mock_bus_t *bus = context;
    bus->calls++;
    bus->slave = slave;
    bus->reg = reg;
    bus->value = value;
    return bus->result;
}

int main(void) {
    mock_bus_t bus = {0};
    assert(airyfirm_fpga_osd_write(true, mock_write, &bus) == 0);
    assert(bus.calls == 1 && bus.slave == 0x64 && bus.reg == 0x84);
    assert(bus.value == 0x11);
    assert(airyfirm_fpga_osd_write(false, mock_write, &bus) == 0);
    assert(bus.calls == 2 && bus.value == 0x01);
    assert((0x11 & 1) == (0x01 & 1));
    bus.result = -1;
    assert(airyfirm_fpga_osd_write(false, mock_write, &bus) == -1);
    assert(bus.calls == 3);
    assert(airyfirm_fpga_osd_write(true, 0, &bus) == -1);
    assert(bus.calls == 3);
    return 0;
}
