#pragma once
/* The measured video rate of Diagnostics V3. It is neither nominal nor
 * configured, but a counter difference over a monotonic time difference.
 *
 *  Display output  the SoC display driver (mkapp/app/ko/disp.ko) counts one
 *                  "irq" per frame it sends out (sync_event_proc) and prints it
 *                  in /sys/class/disp/disp/attr/sys. This is the SoC's output
 *                  into the FPGA, which carries the OSD and menus. The FPGA
 *                  adds the camera's picture after it, so this is NOT the
 *                  camera's frame rate.
 *
 * The recorder is not measured: Diagnostics is no DVR monitor. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define AIRY_DISP_SYS  "/sys/class/disp/disp/attr/sys"

/* Frames sent by the active vdpo output; false when the text has none. */
static inline bool airy_disp_parse(const char *text, uint64_t *frames) {
    const char *p = strstr(text, "vdpo output");
    unsigned long long v;
    if (!p || !(p = strstr(p, "irq:")) || sscanf(p, "irq:%20llu", &v) != 1) return false;
    *frames = v;
    return true;
}

/* count over time -> per second; -1 without a sound pair (first sample,
 * counter restarted, clock stepped, or a gap too short or long to mean "now"). */
static inline double airy_rate(uint64_t n0, uint64_t t0, uint64_t n1, uint64_t t1) {
    if (!t0 || t1 <= t0 || n1 < n0 || t1 - t0 < 500 || t1 - t0 > 3000) return -1;
    return 1000.0 * (double)(n1 - n0) / (double)(t1 - t0);
}

/* /sys/class/thermal/thermal_zone<N>: `type` names the sensor, `temp` is in
 * millidegrees (Linux Documentation/thermal/sysfs-api); some vendor kernels of
 * this SoC family give whole degrees. The two ranges cannot be confused. Only a
 * zone that calls itself the CPU's is one. 0.1 C, or -1. */
static inline int airy_soc_temp_parse(const char *type, const char *temp) {
    char *end;
    if (!type || !temp || !(strstr(type, "cpu") || strstr(type, "soc"))) return -1;
    const long v = strtol(temp, &end, 10);
    if (end == temp || (*end && *end != '\n')) return -1;
    if (v >= 1000 && v <= 150000) return (int)(v / 100);
    if (v >= 1 && v <= 150) return (int)(v * 10);
    return -1;
}
