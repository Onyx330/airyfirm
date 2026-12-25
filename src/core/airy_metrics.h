#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define AIRY_HISTORY 240 /* 60 seconds at 4 Hz; samples carry timestamps */
#define AIRY_STALE_MS 1500
typedef struct {
    uint8_t rssi[2], dlq, status, valid, version, vtx_type, vtx_version, vtx_status, reg;
    uint64_t rssi_at, valid_at, version_at, vtx_at, reg_at;
} airy_rx_t;
typedef struct {
    uint64_t at;
    int16_t rssi[4], dlq[2], vlq, valid, lock;
} airy_history_t;
typedef struct {
    uint64_t losses, last_loss, longest_ms, total_ms, since;
    int previous; /* -1 unknown, 0 absent, 1 present */
} airy_transition_t;
typedef struct {
    bool available;
    double cpu, process_cpu, load, uptime, process_uptime;
    long mem_total, mem_available, rss, threads, cpu_khz;
    uint64_t at;
    char version[64];
    /* Measured, -1 when there is no measurement (airy_video_stats.h). */
    double display_fps;
    int soc_decic; /* the kernel's CPU thermal zone, 0.1 C; -1 none */
} airy_system_t;
typedef struct {
    airy_rx_t rx[2];
    airy_history_t history[AIRY_HISTORY];
    unsigned head, count;
    airy_transition_t signal, lock;
    uint64_t osd_ok, osd_crc_errors, osd_length_errors, osd_at, osd_rate_at;
    double osd_rate;
    uint64_t sampled_at, observation_start;
    airy_system_t system;
    uint64_t config_at, sensor_at, source_changes, mode_changes;
    int mode, ratio43, font, osd_grid, vtx_temp, vtx_type, vtx_version, fc_lock;
    char fc[5];
    int temperature, temperature_peak, fan, input_mv, input_mv_low, thermal;
    double temperature_trend;
    uint64_t lock_since;
} airy_metrics_t;

uint64_t airy_mono_ms(void);
bool airy_fresh(uint64_t at, uint64_t now);
void airy_transition_update(airy_transition_t *s, int value, uint64_t now);
void airy_metrics_rx(unsigned rx, unsigned kind, const uint8_t *values, uint64_t now);
/* kind: 0 RSSI[2]/DLQ/status, 1 valid, 2 version, 3 VTX type/version/status, 4 register */
void airy_metrics_osd(unsigned result); /* 0 accepted, 1 CRC, 2 length */
void airy_metrics_config(int mode,int ratio43,int font,const char *fc,int temp,int type,int version,int lock);
void airy_metrics_grid(int grid);
void airy_metrics_sensor(int temperature,int fan,int input_mv,int thermal);
void airy_metrics_sample(bool observing_hdz, int vlq, bool lock, uint64_t now);
void airy_metrics_snapshot(airy_metrics_t *out);
void airy_metrics_enable(bool enabled);
void airy_metrics_video_enable(bool enabled); /* the display rate: only while V3 is on screen */
bool airy_metrics_system_start(void);
bool airy_cpu_delta(uint64_t total, uint64_t idle, uint64_t prev_total,
                    uint64_t prev_idle, double *percent);
void airy_rssi_stats(const airy_metrics_t *m, int antenna, uint64_t now,
                     int *min, double *avg, int *max, unsigned *count);
/* The lowest DLQ of receiver 0 or 1, or VLQ (which = 2), received in the last
 * 10 s; -1 when there was none. */
int airy_quality_low(const airy_metrics_t *m, int which, uint64_t now);
