/* AIRYFIRM V0.6: Live Diagnostics formatting/placement (host test).
 * All telemetry here is MOCK data, not hardware measurements. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "core/airy_diag.h"

static int count_lines(const char *s) {
    if (!*s)
        return 0;
    int n = 1;
    for (; *s; s++)
        n += *s == '\n';
    return n;
}

static void mock_hdzero(airy_diag_snapshot_t *s) {
    airy_diag_snapshot_init(s);
    s->source = AIRY_SRC_HDZERO;
    s->rx_valid[0] = s->rx_valid[1] = true;
    s->rx_rssi[0] = 76;
    s->rx_rssi[1] = 81;
    s->rx_rssi[2] = 70;
    s->rx_rssi[3] = 66;
    s->vlq = 7;
    s->llock = true;
    s->vtx_temp_raw = 0x80 | 3;
    s->rx_stat = 0x11;
    strcpy(s->channel, "R1");
    s->bw_narrow = 0;
    s->cam_mode = 3; /* VR_540P90 */
    s->cam_reported = true;
    s->goggle_temp_decic = 415;
    s->fan_level = 3;
    s->input_mv = 16240;
    s->sd_ready = true;
    s->rec_active = false;
    s->rec_ts = true;
    s->bitrate_scale = 0;
    s->sd_free_mb = 12000;
}

/* No unit may claim a measurement the firmware does not have. */
static void assert_honest(const char *t) {
    assert(!strchr(t, '%'));     /* no fake percentages */
    assert(!strstr(t, "ms"));    /* no fake latency */
    assert(!strstr(t, "RPM"));   /* fan is a level */
    assert(!strstr(t, "fps"));   /* no measured frame rate */
    assert(!strstr(t, "dBm"));   /* raw RSSI is not calibrated */
}

static void test_levels(void) {
    airy_diag_snapshot_t s;
    mock_hdzero(&s);
    char c[512], st[512], ad[512];
    airy_diag_format(&s, AIRY_DIAG_COMPACT, c, sizeof(c));
    airy_diag_format(&s, AIRY_DIAG_STANDARD, st, sizeof(st));
    airy_diag_format(&s, AIRY_DIAG_ADVANCED, ad, sizeof(ad));
    printf("--- compact (mock)\n%s\n--- standard (mock)\n%s\n--- advanced (mock)\n%s\n", c, st, ad);
    assert(strcmp(c, "VLQ 7/8 | VTX TEMP L3/8 | LLOCK ON") == 0);
    assert(count_lines(c) == 1);
    assert(count_lines(st) > count_lines(c) && count_lines(ad) > count_lines(st));
    assert(strncmp(st, c, strlen(c)) == 0 && strncmp(ad, st, strlen(st)) == 0); /* superset */
    assert(strstr(st, "ANT RAW 76 81 70 66"));
    assert(strstr(st, "CH R1 | WIDE"));
    assert(strstr(st, "GOGGLE 41.5C"));
    assert(strstr(st, "FAN LVL 3"));
    assert(strstr(st, "IN 16.24V"));
    assert(strstr(ad, "VIDEO 540p90 (VTX reported)"));
    assert(strstr(ad, "STAT 0x11"));
    assert(strstr(ad, "REC OFF TS BR Normal | SD FREE 12000MB"));
    assert_honest(c);
    assert_honest(st);
    assert_honest(ad);
    /* VTX temperature is a level, never degrees. */
    assert(!strstr(c, "TEMP 3C") && !strstr(c, "°"));
}

static void test_missing_and_invalid(void) {
    airy_diag_snapshot_t s;
    char t[512];
    mock_hdzero(&s);
    s.rx_valid[0] = s.rx_valid[1] = false; /* no link */
    airy_diag_format(&s, AIRY_DIAG_COMPACT, t, sizeof(t));
    assert(strcmp(t, "VLQ N/A | VTX TEMP N/A | LLOCK ON") == 0);
    mock_hdzero(&s);
    s.vlq = 12;              /* out of range */
    s.vtx_temp_raw = 0x05;   /* valid bit missing */
    s.goggle_temp_decic = AIRY_DIAG_TEMP_UNKNOWN;
    s.fan_level = -1;
    s.input_mv = 0;
    s.llock = false;
    s.channel[0] = 0;
    s.bw_narrow = -1;
    s.cam_mode = 40;
    s.sd_ready = false;
    airy_diag_format(&s, AIRY_DIAG_ADVANCED, t, sizeof(t));
    assert(strstr(t, "VLQ N/A | VTX TEMP N/A | LLOCK OFF"));
    assert(strstr(t, "CH N/A | BW N/A"));
    assert(strstr(t, "GOGGLE N/A | FAN N/A | IN N/A"));
    assert(strstr(t, "VIDEO N/A"));
    assert(strstr(t, "SD NOT READY"));
    mock_hdzero(&s);
    s.vtx_temp_raw = 0x80 | 0x0f; /* level clamps like the native icon */
    airy_diag_format(&s, AIRY_DIAG_COMPACT, t, sizeof(t));
    assert(strstr(t, "VTX TEMP L8/8"));
    s.vtx_temp_raw = 0x80;
    airy_diag_format(&s, AIRY_DIAG_COMPACT, t, sizeof(t));
    assert(strstr(t, "VTX TEMP L1/8"));
    mock_hdzero(&s);
    s.goggle_temp_decic = 9999; /* implausible sensor value */
    airy_diag_format(&s, AIRY_DIAG_STANDARD, t, sizeof(t));
    assert(strstr(t, "GOGGLE N/A"));
}

/* AIRYFIRM V0.6.1 regressions: AF-03 (NCT75 read error shown as 0.1C, sign
 * lost) and AF-08 (compile-time video default labelled "VTX reported"). */
static void test_sensor_and_video_validation(void) {
    airy_diag_snapshot_t s;
    char t[512];
    /* The driver's read-error result is not a temperature. */
    assert(airy_diag_goggle_temp(AIRY_DIAG_SENSOR_READ_ERROR) == AIRY_DIAG_TEMP_UNKNOWN);
    assert(airy_diag_goggle_temp(-1) == AIRY_DIAG_TEMP_UNKNOWN);
    assert(airy_diag_goggle_temp(-401) == AIRY_DIAG_TEMP_UNKNOWN);
    assert(airy_diag_goggle_temp(1501) == AIRY_DIAG_TEMP_UNKNOWN);
    assert(airy_diag_goggle_temp(0) == 0);
    assert(airy_diag_goggle_temp(415) == 415);
    assert(airy_diag_goggle_temp(-5) == -5);
    mock_hdzero(&s);
    s.goggle_temp_decic = airy_diag_goggle_temp(-1); /* exactly the V0.6 emulator case */
    airy_diag_format(&s, AIRY_DIAG_STANDARD, t, sizeof(t));
    assert(strstr(t, "GOGGLE N/A"));
    assert(!strstr(t, "0.1C"));
    /* Negative readings keep their sign (V0.6: -0.5 C printed as "0.5C"). */
    s.goggle_temp_decic = -5;
    airy_diag_format(&s, AIRY_DIAG_STANDARD, t, sizeof(t));
    assert(strstr(t, "GOGGLE -0.5C"));
    s.goggle_temp_decic = -123;
    airy_diag_format(&s, AIRY_DIAG_STANDARD, t, sizeof(t));
    assert(strstr(t, "GOGGLE -12.3C"));
    s.goggle_temp_decic = 7;
    airy_diag_format(&s, AIRY_DIAG_STANDARD, t, sizeof(t));
    assert(strstr(t, "GOGGLE 0.7C"));
    /* Video: no configuration packet yet -> N/A, never the default mode. */
    mock_hdzero(&s);
    s.cam_reported = false;
    s.cam_mode = 7; /* VR_1080P30, the emulator default */
    airy_diag_format(&s, AIRY_DIAG_ADVANCED, t, sizeof(t));
    assert(strstr(t, "VIDEO N/A"));
    assert(!strstr(t, "VTX reported"));
    /* Reported, but the link is gone -> N/A. */
    s.cam_reported = true;
    s.rx_valid[0] = s.rx_valid[1] = false;
    airy_diag_format(&s, AIRY_DIAG_ADVANCED, t, sizeof(t));
    assert(strstr(t, "VIDEO N/A"));
    /* Reported over a live link -> shown. */
    s.rx_valid[0] = true;
    airy_diag_format(&s, AIRY_DIAG_ADVANCED, t, sizeof(t));
    assert(strstr(t, "VIDEO 1080p30 (VTX reported)"));
}

static void test_analog_and_other_sources(void) {
    airy_diag_snapshot_t s;
    char t[512];
    airy_diag_snapshot_init(&s);
    s.source = AIRY_SRC_ANALOG;
    s.analog_rssi_mv = 1875;
    strcpy(s.channel, "R1");
    s.goggle_temp_decic = 380;
    s.fan_level = 2;
    s.input_mv = 12100;
    for (int l = 0; l < AIRY_DIAG_LEVEL_COUNT; l++) {
        airy_diag_format(&s, l, t, sizeof(t));
        /* HDZero-only quantities are never shown on analog. */
        assert(!strstr(t, "VLQ") && !strstr(t, "LLOCK") && !strstr(t, "VTX") &&
               !strstr(t, "ANT RAW") && !strstr(t, "VIDEO"));
        assert(strstr(t, "ANALOG RSSI 1875mV raw"));
        assert_honest(t);
    }
    s.analog_rssi_mv = -1; /* expansion module: RSSI unknown */
    airy_diag_format(&s, AIRY_DIAG_COMPACT, t, sizeof(t));
    assert(strcmp(t, "ANALOG RSSI N/A") == 0);
    s.source = AIRY_SRC_HDMI_IN;
    airy_diag_format(&s, AIRY_DIAG_COMPACT, t, sizeof(t));
    assert(strcmp(t, "HDMI IN") == 0);
}

static void test_buffer_safety(void) {
    airy_diag_snapshot_t s;
    mock_hdzero(&s);
    char small[16];
    memset(small, 'x', sizeof(small));
    airy_diag_format(&s, AIRY_DIAG_ADVANCED, small, sizeof(small));
    assert(small[sizeof(small) - 1] == '\0' || strlen(small) < sizeof(small));
    char one[1];
    airy_diag_format(&s, AIRY_DIAG_ADVANCED, one, 1);
    assert(one[0] == '\0');
    assert(airy_diag_format(NULL, AIRY_DIAG_COMPACT, small, sizeof(small)) == 0);
    for (size_t n = 1; n < 200; n++) {
        char b[200];
        memset(b, 'z', sizeof(b));
        airy_diag_format(&s, AIRY_DIAG_ADVANCED, b, n);
        assert(memchr(b, '\0', n) != NULL);
        for (size_t k = n; k < sizeof(b); k++)
            assert(b[k] == 'z'); /* never writes past out_size */
    }
}

static void test_origin(void) {
    const int screens[][2] = {{1280, 720}, {1920, 1080}};
    const int boxes[][2] = {{300, 30}, {420, 180}, {600, 260}};
    for (int sc = 0; sc < 2; sc++)
        for (int b = 0; b < 3; b++)
            for (int p = 0; p < AIRY_DIAG_POS_COUNT; p++)
                for (int a = 0; a < 2; a++) {
                    int W = screens[sc][0], H = screens[sc][1], w = boxes[b][0], h = boxes[b][1];
                    int x, y;
                    airy_diag_origin(p, W, H, a, w, h, &x, &y);
                    assert(x >= 4 && y >= 4 && x + w <= W - 4 && y + h <= H - 4);
                    /* Corner placement keeps the screen centre clear. */
                    int cx = W / 2, cy = H / 2;
                    assert(!(x <= cx && cx <= x + w && y <= cy && cy <= y + h));
                    if (a) { /* inside the 4:3 picture area */
                        int left = (W - H * 4 / 3) / 2;
                        assert(x >= left && x + w <= left + H * 4 / 3);
                    }
                    if (p == AIRY_DIAG_POS_TOP_LEFT || p == AIRY_DIAG_POS_TOP_RIGHT)
                        assert(y == AIRY_DIAG_MARGIN_TOP);
                }
    /* Oversized box is clamped onto the screen. */
    int x, y;
    airy_diag_origin(AIRY_DIAG_POS_BOTTOM_RIGHT, 1280, 720, false, 2000, 900, &x, &y);
    assert(x == 4 && y == 4);
}

static void test_refresh_gate(void) {
    uint32_t last = 0;
    for (uint32_t t = 0; t < 10000; t += 10)
        assert(!airy_diag_due(false, t, &last)); /* Off: never samples */
    assert(last == 0);
    int fires = 0;
    for (uint32_t t = 1000; t < 3000; t += 10)
        fires += airy_diag_due(true, t, &last);
    assert(fires == 8); /* 2 s at 250 ms */
    /* tick wrap-around */
    last = 0xFFFFFF00u;
    assert(!airy_diag_due(true, 0xFFFFFF10u, &last));
    assert(airy_diag_due(true, 0x00000100u, &last));
    assert(!airy_diag_due(true, 5, NULL));
}

int main(void) {
    test_levels();
    test_missing_and_invalid();
    test_sensor_and_video_validation();
    test_analog_and_other_sources();
    test_buffer_safety();
    test_origin();
    test_refresh_gate();
    puts("test_diag: all checks passed");
    return 0;
}
