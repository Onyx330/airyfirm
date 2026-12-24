#pragma once
/* Measured video rates for Diagnostics V3. No value here is nominal or
 * configured: each is a counter difference over a monotonic time difference.
 *
 *  Display output  the SoC display driver (mkapp/app/ko/disp.ko) counts one
 *                  "irq" per frame it sends out (sync_event_proc) and prints it
 *                  in /sys/class/disp/disp/attr/sys. This is the SoC's output
 *                  into the FPGA, which carries the OSD and menus. The FPGA
 *                  adds the camera's picture after it, so this is NOT the
 *                  camera's frame rate.
 *  DVR encode      the record daemon counts every frame and byte the hardware
 *                  encoder hands it (vi2venc_frameProc). It exists only while
 *                  recording and is NOT the radio's bitrate.
 *
 * Header only: shared by the UI and the separate record process. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define AIRY_DISP_SYS  "/sys/class/disp/disp/attr/sys"
#define AIRY_ENCSTAT   "/tmp/airy_encstat"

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

typedef struct {
    uint64_t at; /* CLOCK_MONOTONIC ms at the start of the current window */
    uint32_t frames;
    uint64_t bytes;
} airy_encstat_t;

static inline uint64_t airy_stat_ms(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return 0;
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}

/* One encoded frame. True once a second, with the line to publish. */
static inline bool airy_encstat_frame(airy_encstat_t *s, uint32_t bytes, uint64_t now, char *line, size_t n) {
    if (!s->at || now < s->at) { /* the first frame opens the window */
        s->at = now; s->frames = 0; s->bytes = 0;
        return false;
    }
    s->frames++;
    s->bytes += bytes;
    const uint64_t ms = now - s->at;
    if (ms < 1000) return false;
    snprintf(line, n, "%llu %u %llu %llu\n", (unsigned long long)now, (unsigned)s->frames,
             (unsigned long long)s->bytes, (unsigned long long)ms);
    s->at = now; s->frames = 0; s->bytes = 0;
    return true;
}

static inline bool airy_encstat_parse(const char *line, uint64_t *at, double *fps, double *mbps) {
    unsigned long long t, bytes, ms;
    unsigned frames;
    char end;
    /* The newline is the last byte written: a line without it is half written. */
    if (sscanf(line, "%llu %u %llu %llu%c", &t, &frames, &bytes, &ms, &end) != 5 || end != '\n') return false;
    if (ms < 1000 || ms > 10000 || frames > ms) return false;
    *at = t;
    *fps = 1000.0 * frames / (double)ms;
    *mbps = 8.0 * (double)bytes / (double)ms / 1000.0;
    return true;
}
