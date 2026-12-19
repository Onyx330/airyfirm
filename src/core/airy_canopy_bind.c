/* SPDX-License-Identifier: GPL-3.0-only */
#include "airy_canopy_bind.h"
#include "airy_link_estimate.h"
#include <stdio.h>
#include <string.h>

static void figure(airy_canopy_figure_t *f, bool known, const char *value, const char *unit, bool stale) {
    f->shown = true;
    f->known = known;
    /* Bounded on purpose: a figure is never longer than its slot. */
    _Static_assert(sizeof(f->value) == 16 && sizeof(f->unit) == 8, "figure text sizes");
    snprintf(f->value, sizeof(f->value), "%.15s", known ? value : "--");
    snprintf(f->unit, sizeof(f->unit), "%.7s", known ? unit : "");
    f->stale = stale;
}

static void track(airy_canopy_track_t *t, const char *label, bool known, float level, int segments,
                  bool accent, bool stale) {
    t->shown = true;
    snprintf(t->label, sizeof(t->label), "%s", label);
    t->level = known ? (level < 0 ? 0 : level > 1 ? 1 : level) : 0;
    t->segments = (uint8_t)segments;
    t->accent = accent;
    t->stale = stale;
}

static void text(airy_canopy_row_t *r, const char *s, int alert, int gap) {
    if (r->nparts >= AIRY_CANOPY_PARTS || !s || !*s) return;
    airy_canopy_part_t *p = &r->parts[r->nparts++];
    p->kind = AIRY_CANOPY_PART_TEXT;
    p->alert = (uint8_t)alert;
    p->gap = (uint8_t)gap;
    _Static_assert(sizeof(p->text) == 40, "row part text size");
    snprintf(p->text, sizeof(p->text), "%.39s", s);
}

/* ui/canopy.hpp temperature_alert: amber from 70 C, red from 85 C. */
static int temperature_alert(int c) { return c >= 85 ? 2 : c >= 70 ? 1 : 0; }

static void fmt_float(char *out, size_t n, float v, int dec) {
    /* Without printf's %f: the C library is not trusted for it on every
     * target, and only small positive values occur. */
    if (v < 0) v = 0;
    const long scale = dec == 2 ? 100 : dec == 1 ? 10 : 1;
    const long x = (long)(v * scale + 0.5f);
    if (dec == 0) snprintf(out, n, "%ld", x);
    else snprintf(out, n, "%ld.%0*ld", x / scale, dec, x % scale);
}

void airy_canopy_bind(const airy_diag_snapshot_t *s, const airy_metrics_t *m,
                      const airy_fc_telem_t *fc, uint64_t now,
                      airy_canopy_panel_t *l, airy_canopy_panel_t *r) {
    airy_canopy_panel_init(l);
    airy_canopy_panel_init(r);
    char buf[48];

    /* ---- LEFT: the aircraft ---- */
    const bool fc_ok = fc && fc->status == 0;
    const bool stale = !fc || !fc->fresh || fc->still;   /* dimmed: perhaps no longer live */
    /* kestrel-gnd: the headline is the cell (per cell by default), else the
     * pack; the flight pack's warning colours it, LAND NOW blinking. */
    const int alert = fc_ok ? fc->batt_alert : 0;
    const bool blink = alert == 2 && (now / 200) % 2 == 1;
    if (fc_ok && fc->cell_v.have) {
        fmt_float(buf, sizeof(buf), fc->cell_v.value, 2);
        figure(&l->figures[0], true, buf, "V", stale);
    } else if (fc_ok && fc->pack_v.have) {
        fmt_float(buf, sizeof(buf), fc->pack_v.value, fc->pack_v.value >= 10 ? 1 : 2);
        figure(&l->figures[0], true, buf, "V", stale);
    } else {
        figure(&l->figures[0], false, "", "V", true);
    }
    if (l->figures[0].known) { l->figures[0].alert = (uint8_t)alert; l->figures[0].blink = blink; }
    if (fc_ok && fc->amps.have) {
        fmt_float(buf, sizeof(buf), fc->amps.value, 1);
        figure(&l->figures[1], true, buf, "A", stale);
    }
    const bool have_cell = fc_ok && fc->cell_v.have;
    track(&l->tracks[0], "CELL", have_cell, have_cell ? airy_fc_cell_level(fc->cell_v.value) : 0,
          AIRY_CANOPY_SEGS_MAIN, false, stale);
    if (have_cell && alert) {
        /* A warning's CELL track never reads empty (kWarnedCellLevel). */
        if (l->tracks[0].level < 0.12f) l->tracks[0].level = 0.12f;
        l->tracks[0].alert = (uint8_t)alert; l->tracks[0].blink = blink;
    }
    track(&l->tracks[1], "SAG", have_cell, airy_fc_sag_level(fc), AIRY_CANOPY_SEGS_MAIN, true, stale);
    /* The state slot: DISARMED when Betaflight shows it; the pack warning
     * taking turns with it every 1.2 s. ARMED is never asserted. */
    if (fc_ok && fc->disarmed) snprintf(l->state, sizeof(l->state), "DISARMED");
    /* Betaflight's own warning (its OSD may be hidden): it takes the slot. */
    if (fc_ok && fc->warn_level) {
        snprintf(l->state, sizeof(l->state), "%s", fc->warn);
        l->state_alert = (uint8_t)fc->warn_level;
        if (fc->warn_level == 2 && (now / 200) % 2 == 1) l->state_opacity = 0.30f;
    }
    if (alert) {
        const bool warning_turn = !l->state[0] || (!l->state_alert && (now / 1200) % 2 == 0) ||
                                  (l->state_alert && l->state_alert < alert);
        if (warning_turn) {
            snprintf(l->state, sizeof(l->state), "%s", alert == 2 ? "LAND NOW" : "LOW BATT");
            l->state_alert = (uint8_t)alert;
            if (blink) l->state_opacity = 0.30f;
        }
    }
    l->recording = s && s->rec_active;
    /* Blinks only while recording: an idle wing must not change (and be
     * repainted) every 500 ms. */
    l->rec_dot = l->recording && (now / 500) % 2 == 0;
    l->rows[0].shown = true;
    l->rows[0].icon = AIRY_CANOPY_ICON_DRONE;
    if (fc_ok && fc->have_mode) text(&l->rows[0], fc->mode, 0, 0);
    if (fc_ok && fc->fly_s.have) {
        const int t = (int)fc->fly_s.value;
        snprintf(buf, sizeof(buf), "%s%d'%02d\"", l->rows[0].nparts ? " \xe2\x80\xa2 " : "", t / 60, t % 60);
        text(&l->rows[0], buf, 0, 0);
    }
    if (!l->rows[0].nparts) {
        if (fc && fc->status == AIRY_FC_UNSUPPORTED && m && m->fc[0]) {
            snprintf(buf, sizeof(buf), "%s --", m->fc);
            text(&l->rows[0], buf, 0, 0);
        } else {
            text(&l->rows[0], "FC --", 0, 0);
        }
    }
    l->rows[1].shown = true;
    l->rows[1].icon = AIRY_CANOPY_ICON_GOGGLES;
    if (s && s->goggle_temp_decic != AIRY_DIAG_TEMP_UNKNOWN) {
        const int c = s->goggle_temp_decic / 10;
        snprintf(buf, sizeof(buf), "%dC", c);
        text(&l->rows[1], buf, temperature_alert(c), 0);
    } else {
        text(&l->rows[1], "--C", 0, 0);
    }
    if (s && s->input_mv > 500) {
        snprintf(buf, sizeof(buf), "%d.%dV", s->input_mv / 1000, (s->input_mv % 1000) / 100);
        text(&l->rows[1], buf, 0, 16);
    }

    /* ---- RIGHT: the links, kestrel-gnd's default layout ----
     * big Speed, small Distance, small2 the link's dB; RC and VIDEO tracks;
     * the air unit's row and the video row. An ESTIMATE (airy_link_estimate)
     * is always written with a leading "~". */
    const bool hdzero = s && s->source == AIRY_SRC_HDZERO;
    const bool locked = hdzero && s->llock;
    if (fc_ok && fc->speed_kmh.have) {
        fmt_float(buf, sizeof(buf), fc->speed_kmh.value, 0);
        figure(&r->figures[0], true, buf, "km/h", stale);
    } else {
        figure(&r->figures[0], false, "", "km/h", true);
    }
    if (fc_ok && fc->dist_m.have) {
        const float d = fc->dist_m.value;
        if (d >= 1000) { fmt_float(buf, sizeof(buf), d / 1000.0f, 2); figure(&r->figures[1], true, buf, "km", stale); }
        else { fmt_float(buf, sizeof(buf), d, 0); figure(&r->figures[1], true, buf, "m", stale); }
    }
    /* The link's dB: the best antenna of a receiver that reports valid. */
    int margin = -1;
    if (hdzero) {
        for (int i = 0; i < 4; i++) {
            if (!s->rx_valid[i / 2]) continue;
            const int db = airy_est_margin_db(s->rx_rssi[i]);
            if (db > margin) margin = db;
        }
    }
    if (margin >= 0) {
        snprintf(buf, sizeof(buf), "~%d", margin);
        figure(&r->figures[2], true, buf, "dB", false);
    }
    /* The control link (kestrel-gnd: RC, "RC --" where the FC shows none). */
    const bool have_lq = fc_ok && fc->lq_pct.have;
    track(&r->tracks[0], have_lq ? "RC LQ" : "RC --", have_lq, have_lq ? fc->lq_pct.value / 100.0f : 0,
          AIRY_CANOPY_SEGS_MAIN, false, have_lq && stale);
    /* VIDEO: the receiver's video link quality (0..8) on the thin track,
     * amber from 3, red from 1 (kestrel-gnd's link warning colours). */
    const int vlq = hdzero && s->vlq >= 0 && s->vlq <= 8 ? s->vlq : -1;
    track(&r->tracks[1], "VIDEO", vlq >= 0, vlq / 8.0f, AIRY_CANOPY_SEGS_THIN, true, false);
    if (vlq >= 0) r->tracks[1].link_alert = (uint8_t)(vlq <= 1 ? 2 : vlq <= 3 ? 1 : 0);
    /* The air unit: frequency, TX power (Betaflight's VTX element, when the
     * pilot shows it), temperature (estimated from the VTX's level). */
    r->rows[0].shown = true;
    r->rows[0].icon = AIRY_CANOPY_ICON_DRONE;
    if (hdzero && s->channel_mhz > 0) snprintf(buf, sizeof(buf), "VTX %dMHz", s->channel_mhz);
    else if (hdzero && s->channel[0]) snprintf(buf, sizeof(buf), "VTX %s", s->channel);
    else snprintf(buf, sizeof(buf), "VTX --");
    text(&r->rows[0], buf, 0, 0);
    if (fc_ok && fc->have_vtx_pwr) {
        snprintf(buf, sizeof(buf), " \xe2\x80\xa2 %s", fc->vtx_pit ? "PIT" : fc->vtx_pwr);
        text(&r->rows[0], buf, 0, 0);
    }
    int vtx_c = 0; bool at_least = false, heat = false;
    if (hdzero && airy_est_vtx_temp(s->vtx_temp_raw, &vtx_c, &at_least, &heat)) {
        if (heat) snprintf(buf, sizeof(buf), " \xe2\x80\xa2 HOT");
        else snprintf(buf, sizeof(buf), " \xe2\x80\xa2 ~%dC%s", vtx_c, at_least ? "+" : "");
        text(&r->rows[0], buf, heat ? 2 : at_least ? 1 : 0, 0);
    }
    /* The video row, as kestrel-gnd's rate_line: rate, latency, mode. The
     * received rate cannot be measured on HDZero: N/A, never a nominal. */
    r->rows[1].shown = true;
    r->rows[1].icon = AIRY_CANOPY_ICON_GOGGLES;
    const char *mode = airy_diag_video_mode_name(s ? s->cam_mode : -1);
    const bool mode_known = hdzero && s->cam_reported && mode[0] != 'N';
    if (locked && mode_known) {
        const int ms = airy_est_latency_ms(airy_est_mode_fps(mode));
        char lat[16] = "--";
        if (ms > 0) snprintf(lat, sizeof(lat), "~%dms", ms);
        snprintf(buf, sizeof(buf), "Mbps N/A \xe2\x80\xa2 %s \xe2\x80\xa2 %s", lat, mode);
    } else {
        snprintf(buf, sizeof(buf), "Mbps N/A \xe2\x80\xa2 -- \xe2\x80\xa2 %s", mode_known ? mode : "--");
    }
    text(&r->rows[1], buf, 0, 0);
    /* The right blade's word when the picture is not locked (kestrel: IDLE,
     * the panel dimmed to its idle floor, holding the last readings). */
    if (hdzero && !s->llock) {
        snprintf(r->state, sizeof(r->state), "IDLE");
        r->dim = r->rail_dim = 0.5f;
    }
}
