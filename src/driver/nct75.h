#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    NCT_RIGHT = 0,
    NCT_TOP = 1,
    NCT_LEFT = 2,
} nct_type_t;

typedef struct {
    int top;
    int left;
    int right;
    int is_rescuing;
    int is_overheat;
} sys_temperature_t;

extern sys_temperature_t g_temperature;

/* nct_read_temperature() result when the sensor cannot be read (unknown
 * hardware revision, missing or unreadable sysfs node). It is not a
 * temperature and must never be shown as one. */
#define NCT_TEMP_READ_ERROR (-1)

int nct_read_temperature(nct_type_t type);

#ifdef __cplusplus
}
#endif
