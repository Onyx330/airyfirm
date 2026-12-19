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
    airy_canopy_bind(&s, &m, NULL, 100000, &l, &r);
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
    assert(row_has(&r.rows[1], "Mbps N/A \xe2\x80\xa2 -- \xe2\x80\xa2 --"));   /* rate, latency, mode */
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
    airy_canopy_bind(&s, &m, NULL, now, &l, &r);
    assert(l.recording);
    assert(row_has(&l.rows[0], "FC --"));        /* no FC OSD read: nothing claimed */
    assert(row_has(&l.rows[1], "71C") && l.rows[1].parts[0].alert == 1);   /* amber from 70 C */
    assert(row_has(&l.rows[1], "12.4V"));
    /* Right wing, kestrel-gnd's layout: no GPS speed, no distance. */
    assert(!r.figures[0].known && !r.figures[1].shown);
    assert(!r.figures[2].shown);                               /* no receiver valid: no dB */
    assert(!strcmp(r.tracks[0].label, "RC --") && r.tracks[0].level == 0);   /* control link: FC only */
    assert(!strcmp(r.tracks[1].label, "VIDEO") && r.tracks[1].level == 0.75f &&
           r.tracks[1].segments == AIRY_CANOPY_SEGS_THIN && r.tracks[1].link_alert == 0);
    assert(row_has(&r.rows[0], "VTX 5658MHz") && r.rows[0].nparts == 1);    /* no power, no temp reported */
    /* Estimates carry "~": 540p90 is 1000/90 + 3 = 14 ms; the received
     * rate has no counter: N/A, never a number. */
    assert(row_has(&r.rows[1], "Mbps N/A \xe2\x80\xa2 ~14ms \xe2\x80\xa2 540p90"));
    assert(r.state[0] == 0 && r.dim == 1.0f);
    /* The link's dB: the best antenna of a valid receiver, never of an invalid one. */
    s.rx_valid[0] = false; s.rx_valid[1] = true;
    s.rx_rssi[0] = 0x10; s.rx_rssi[1] = 0x10; s.rx_rssi[2] = 0x50; s.rx_rssi[3] = 0x90;
    airy_canopy_bind(&s, &m, NULL, now, &l, &r);
    assert(r.figures[2].known && !strcmp(r.figures[2].value, "~12") && !strcmp(r.figures[2].unit, "dB"));
    /* VTX temperature level 4: ~50 C; level 8: at least 68 C, amber; heat protection: HOT, red. */
    s.vtx_temp_raw = 0x84;
    airy_canopy_bind(&s, &m, NULL, now, &l, &r);
    assert(row_has(&r.rows[0], "~50C") && r.rows[0].parts[1].alert == 0);
    s.vtx_temp_raw = 0x88;
    airy_canopy_bind(&s, &m, NULL, now, &l, &r);
    assert(row_has(&r.rows[0], "~68C+") && r.rows[0].parts[1].alert == 1);
    s.vtx_temp_raw = 0xC8;
    airy_canopy_bind(&s, &m, NULL, now, &l, &r);
    assert(row_has(&r.rows[0], "HOT") && r.rows[0].parts[1].alert == 2);
    s.vtx_temp_raw = 0x04;                                     /* bit 7 clear: not reported */
    airy_canopy_bind(&s, &m, NULL, now, &l, &r);
    assert(r.rows[0].nparts == 1);
    /* Narrow: still no rate; a weak link turns the VIDEO track amber, then red. */
    s.bw_narrow = 1; s.vlq = 3;
    airy_canopy_bind(&s, &m, NULL, now, &l, &r);
    assert(row_has(&r.rows[1], "Mbps N/A") && r.tracks[1].link_alert == 1);
    s.vlq = 1;
    airy_canopy_bind(&s, &m, NULL, now, &l, &r);
    assert(r.tracks[1].link_alert == 2);
    /* Not locked: no estimate is made for a picture that is not there. */
    s.llock = false;
    airy_canopy_bind(&s, &m, NULL, now, &l, &r);
    assert(row_has(&r.rows[1], "Mbps N/A \xe2\x80\xa2 -- \xe2\x80\xa2 540p90") && !strcmp(r.state, "IDLE"));
    /* The mode is only shown once the VTX has reported it. */
    s.cam_reported = false;
    airy_canopy_bind(&s, &m, NULL, now, &l, &r);
    assert(!row_has(&r.rows[1], "540p90"));
}

/* Phase 3: what the Betaflight OSD reader found fills the aircraft's wing. */
static void test_fc(void) {
    airy_diag_snapshot_t s;
    static airy_metrics_t m;
    snapshot_unknown(&s);
    memset(&m, 0, sizeof(m));
    airy_fc_telem_t fc;
    airy_fc_telem_reset(&fc);
    const uint64_t now = 900000;
    fc.status = 0; fc.fresh = true;
    fc.cell_v = (airy_fc_value_t){true, 3.92f, now};
    fc.pack_v = (airy_fc_value_t){true, 15.7f, now};
    fc.amps = (airy_fc_value_t){true, 12.4f, now};
    fc.lq_pct = (airy_fc_value_t){true, 99, now};
    fc.speed_kmh = (airy_fc_value_t){true, 58, now};
    fc.fly_s = (airy_fc_value_t){true, 323, now};
    fc.have_mode = true; strcpy(fc.mode, "ACRO");
    fc.disarmed = true;
    airy_canopy_panel_t l, r;
    airy_canopy_bind(&s, &m, &fc, now, &l, &r);
    assert(l.figures[0].known && !strcmp(l.figures[0].value, "3.92") && !strcmp(l.figures[0].unit, "V"));
    assert(l.figures[1].known && !strcmp(l.figures[1].value, "12.4") && !strcmp(l.figures[1].unit, "A"));
    assert(!l.figures[0].stale);
    assert(l.tracks[0].level > 0.68f && l.tracks[0].level < 0.70f);   /* (3.92-3.30)/0.90 */
    assert(!strcmp(l.state, "DISARMED") && !l.armed);
    assert(row_has(&l.rows[0], "ACRO") && row_has(&l.rows[0], "5'23\""));
    assert(!strcmp(r.tracks[0].label, "RC LQ") && r.tracks[0].level > 0.98f);
    assert(r.figures[0].known && !strcmp(r.figures[0].value, "58") && !strcmp(r.figures[0].unit, "km/h"));
    assert(!r.figures[1].shown);
    /* Home distance, the VTX's power from Betaflight's VTX element. */
    fc.dist_m = (airy_fc_value_t){true, 1234, now};
    fc.have_vtx_pwr = true; strcpy(fc.vtx_pwr, "25mW");
    s.channel_mhz = 5658;
    airy_canopy_bind(&s, &m, &fc, now, &l, &r);
    assert(r.figures[1].known && !strcmp(r.figures[1].value, "1.23") && !strcmp(r.figures[1].unit, "km"));
    assert(row_has(&r.rows[0], "VTX 5658MHz") && row_has(&r.rows[0], "25mW"));
    fc.vtx_pit = true;
    airy_canopy_bind(&s, &m, &fc, now, &l, &r);
    assert(row_has(&r.rows[0], "PIT"));
    /* Betaflight's own warning takes the state slot, over DISARMED. */
    fc.warn_level = 2; strcpy(fc.warn, "FAILSAFE");
    airy_canopy_bind(&s, &m, &fc, 3600, &l, &r);
    assert(!strcmp(l.state, "FAILSAFE") && l.state_alert == 2);
    fc.batt_alert = 1;                                 /* LOW BATT never hides a FAILSAFE */
    airy_canopy_bind(&s, &m, &fc, 2400, &l, &r);
    assert(!strcmp(l.state, "FAILSAFE"));
    fc.warn_level = 1; strcpy(fc.warn, "RSSI LOW"); fc.batt_alert = 2;   /* LAND NOW outranks it */
    airy_canopy_bind(&s, &m, &fc, 3600, &l, &r);
    assert(!strcmp(l.state, "LAND NOW") && l.state_alert == 2);
    fc.warn_level = 0; fc.warn[0] = 0; fc.batt_alert = 0;
    /* No cell element: the pack is the headline. */
    fc.cell_v.have = false;
    airy_canopy_bind(&s, &m, &fc, now, &l, &r);
    assert(!strcmp(l.figures[0].value, "15.7") && l.tracks[0].level == 0);
    /* LAND NOW: the warning takes the state slot in turns and colours the figure. */
    fc.cell_v.have = true; fc.batt_alert = 2;
    airy_canopy_bind(&s, &m, &fc, 2400, &l, &r);      /* (2400/1200)%2 == 0: the warning's turn */
    assert(!strcmp(l.state, "LAND NOW") && l.state_alert == 2 && l.figures[0].alert == 2);
    airy_canopy_bind(&s, &m, &fc, 3600, &l, &r);      /* DISARMED's turn */
    assert(!strcmp(l.state, "DISARMED"));
    /* A stale grid dims what is still held. */
    fc.fresh = false;
    airy_canopy_bind(&s, &m, &fc, now, &l, &r);
    assert(l.figures[0].stale);
    /* Unsupported variant: nothing from it, the variant named. */
    airy_fc_telem_reset(&fc);
    fc.status = AIRY_FC_UNSUPPORTED;
    memcpy(m.fc, "INAV", 5);
    airy_canopy_bind(&s, &m, &fc, now, &l, &r);
    assert(!l.figures[0].known && row_has(&l.rows[0], "INAV --") && !strcmp(r.tracks[0].label, "RC --"));
}

int main(void) {
    test_nothing_known();
    test_fc();
    test_known();
    puts("Canopy data binding: no invented readings PASS");
    return 0;
}
