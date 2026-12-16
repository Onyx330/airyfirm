/* AIRYFIRM V4 phase 4: the estimate models give what their sources say. */
#include "core/airy_link_estimate.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    /* Mode names as airy_diag_video_mode_name writes them. */
    assert(airy_est_mode_fps("540p90") == 90 && airy_est_mode_fps("720p60") == 60);
    assert(airy_est_mode_fps("1080p30") == 30 && airy_est_mode_fps("N/A") == 0 && airy_est_mode_fps(NULL) == 0);
    assert(airy_est_mode_fps("540p") == 0);
    /* HDZero's published 14.1 ms at 90 fps; the same model at 60 and 30 fps. */
    assert(airy_est_latency_ms(90) == 14 && airy_est_latency_ms(60) == 20 && airy_est_latency_ms(30) == 36);
    assert(airy_est_latency_ms(0) == -1);
    assert(airy_est_mbps10(false) == 250 && airy_est_mbps10(true) == 157);
    /* Margin: 0 dB at the 1-bar threshold, 6 dB a bar, capped. */
    assert(airy_est_margin_db(0x90) == 0 && airy_est_margin_db(0x70) == 6 && airy_est_margin_db(0x10) == 24);
    assert(airy_est_margin_db(0xFF) == 0 && airy_est_margin_db(0x00) == 27);
    /* VTX temperature: level -> the middle of its hdzero-vtx range. */
    int c = 0; bool top = false, heat = false;
    assert(!airy_est_vtx_temp(0x04, &c, &top, &heat));
    assert(airy_est_vtx_temp(0x84, &c, &top, &heat) && c == 50 && !top && !heat);
    assert(airy_est_vtx_temp(0x88, &c, &top, &heat) && c == 68 && top);
    assert(airy_est_vtx_temp(0xCF, &c, &top, &heat) && c == 68 && top && heat);   /* out-of-range level clamped */
    assert(airy_est_vtx_temp(0x80, &c, NULL, NULL) && c == 25);
    puts("Link estimates (sources in airy_link_estimate.h): PASS");
    return 0;
}
