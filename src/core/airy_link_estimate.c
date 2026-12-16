/* AIRYFIRM V4 phase 4 - estimates; the models and sources are in the header. */
#include "airy_link_estimate.h"
#include <stddef.h>

int airy_est_mode_fps(const char *m) {
    if (!m) return 0;
    for (const char *p = m; *p; p++) {
        if (*p == 'p' && p > m && p[-1] >= '0' && p[-1] <= '9') {
            int fps = 0, n = 0;
            for (const char *q = p + 1; *q >= '0' && *q <= '9' && n < 4; q++, n++) fps = fps * 10 + (*q - '0');
            return n ? fps : 0;
        }
    }
    return 0;
}

int airy_est_latency_ms(int fps) {
    if (fps <= 0) return -1;
    /* 1000 / fps + 3, rounded to the nearest ms, in integers. */
    return (2000 / fps + 6 + 1) / 2;
}

int airy_est_mbps10(bool narrow) {
    return narrow ? 250 * 17 / 27 : 250;
}

int airy_est_margin_db(uint8_t raw) {
    /* 1-bar threshold 0x90 is 0 dB; every 0x20 codes stronger is 6 dB. */
    int db = ((0x90 - (int)raw) * 6) / 0x20;
    return db < 0 ? 0 : db > 30 ? 30 : db;
}

bool airy_est_vtx_temp(uint8_t info, int *celsius, bool *at_least, bool *heat_protect) {
    if (!(info & 0x80)) return false;
    /* level n covers temperature_level() 2n..2n+1 (hardware.c ret_lut). */
    static const int mid[9] = {25, 34, 40, 45, 50, 55, 60, 65, 68};
    int level = info & 0x0F;
    if (level > 8) level = 8;
    if (celsius) *celsius = mid[level];
    if (at_least) *at_least = level == 8;
    if (heat_protect) *heat_protect = (info & 0x40) != 0;
    return true;
}
