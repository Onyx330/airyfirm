/* SPDX-License-Identifier: GPL-3.0-only
 *
 * AIRYFIRM V4 Canopy: the wings show only what is measured, reported or
 * configured; everything else is "--" or absent.
 */
#include "core/airy_canopy_bind.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool row_has(const airy_canopy_row_t *r, const char *needle) {
    for (int i = 0; i < r->nparts; i++)
        if (strstr(r->parts[i].text, needle)) return true;
    return false;
}

static void snapshot_unknown(airy_diag_snapshot_t *s) {
    memset(s, 0, sizeof(*s));
    s->source = AIRY_SRC_HDZERO;
    s->vlq = -1;
    s->cam_mode = -1;
    s->goggle_temp_decic = AIRY_DIAG_TEMP_UNKNOWN;
    s->input_mv = -1;
    s->bw_narrow = -1;
}

static void test_nothing_known(void) {
    airy_diag_snapshot_t s;
    static airy_metrics_t m;
    snapshot_unknown(&s);
    memset(&m, 0, sizeof(m));
    airy_canopy_panel_t l, r;
    airy_canopy_bind(&s, &m, 100000, &l, &r);
    /* Left: no FC telemetry through DisplayPort. */
    assert(!l.figures[0].known && !strcmp(l.figures[0].value, "--"));
    assert(l.tracks[0].level == 0 && l.tracks[1].level == 0 && l.tracks[0].stale);
    assert(l.state[0] == 0);                 /* no arm state asserted */
    assert(!l.recording);
    assert(row_has(&l.rows[0], "FC --") && row_has(&l.rows[1], "--C"));
    /* Right: no fresh receiver data. */
    assert(!r.figures[0].known && !strcmp(r.figures[0].value, "--"));
    assert(!r.figures[1].known);
    assert(r.tracks[0].level == 0 && r.tracks[1].level == 0);
    assert(row_has(&r.rows[1], "-- \xe2\x80\xa2 -- \xe2\x80\xa2 --"));   /* rate, latency, mode */
    assert(!strcmp(r.state, "IDLE"));        /* not locked */
}

static void test_known(void) {
    airy_diag_snapshot_t s;
    static airy_metrics_t m;
    snapshot_unknown(&s);
    memset(&m, 0, sizeof(m));
    const uint64_t now = 500000;
    s.vlq = 6; s.llock = true; s.rec_active = true;
    snprintf(s.channel, sizeof(s.channel), "R1"); s.channel_mhz = 5658; s.bw_narrow = 0;
    s.cam_mode = 3; s.cam_reported = true;     /* 540p90, VTX reported */
    s.goggle_temp_decic = 712; s.input_mv = 12460;
    m.rx[0].dlq = 97; m.rx[0].rssi_at = now - 100;
    m.rx[1].dlq = 91; m.rx[1].rssi_at = now - 100;
    memcpy(m.fc, "BTFL", 5); m.config_at = now - 1000;
    airy_canopy_panel_t l, r;
    airy_canopy_bind(&s, &m, now, &l, &r);
    assert(l.recording);
    assert(row_has(&l.rows[0], "BTFL"));
    assert(row_has(&l.rows[1], "71C") && l.rows[1].parts[0].alert == 1);   /* amber from 70 C */
    assert(row_has(&l.rows[1], "12.4V"));
    assert(r.figures[0].known && !strcmp(r.figures[0].value, "91"));        /* worse receiver */
    assert(r.figures[1].known && !strcmp(r.figures[1].value, "6"));
    assert(r.tracks[0].level > 0.90f && r.tracks[0].level < 0.92f);
    assert(r.tracks[1].level == 0.75f && r.tracks[1].segments == AIRY_CANOPY_SEGS_THIN);
    assert(row_has(&r.rows[0], "VTX R1 5658MHz") && row_has(&r.rows[0], "WIDE"));
    assert(row_has(&r.rows[1], "-- \xe2\x80\xa2 -- \xe2\x80\xa2 540p90"));   /* Mbps, latency stay "--" */
    assert(r.state[0] == 0 && r.dim == 1.0f);
    /* A stale receiver is not shown as a reading. */
    m.rx[1].rssi_at = now - 5000;
    airy_canopy_bind(&s, &m, now, &l, &r);
    assert(!r.figures[0].known);
    /* The mode is only shown once the VTX has reported it. */
    s.cam_reported = false;
    airy_canopy_bind(&s, &m, now, &l, &r);
    assert(!row_has(&r.rows[1], "540p90"));
}

int main(void) {
    test_nothing_known();
    test_known();
    puts("Canopy data binding: no invented readings PASS");
    return 0;
}
