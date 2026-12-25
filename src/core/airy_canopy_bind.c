/* SPDX-License-Identifier: GPL-3.0-only */
#include "airy_canopy_bind.h"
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
    }
    if (l->figures[0].known) { l->figures[0].alert = (uint8_t)alert; l->figures[0].blink = blink; }
    if (fc_ok && fc->amps.have) {
        fmt_float(buf, sizeof(buf), fc->amps.value, 1);
        figure(&l->figures[1], true, buf, "A", stale);
    }
    /* A pack of several cells: the headline is the cell, the pack stands in the
     * row below. A 1S pack is its cell and is not said twice. */
    const bool have_cell = fc_ok && fc->cell_v.have;
    const bool pack_too = have_cell && fc->pack_v.have;
    /* A bar exists only with a reading behind it: none is drawn empty. */
    if (have_cell) {
        track(&l->tracks[0], "CELL", true, airy_fc_cell_level(fc->cell_v.value), AIRY_CANOPY_SEGS_MAIN, false, stale);
        track(&l->tracks[1], "SAG", true, airy_fc_sag_level(fc), AIRY_CANOPY_SEGS_MAIN, true, stale);
    }
    if (have_cell && alert) {
        /* A warning's CELL track never reads empty (kWarnedCellLevel). */
        if (l->tracks[0].level < 0.12f) l->tracks[0].level = 0.12f;
        l->tracks[0].alert = (uint8_t)alert; l->tracks[0].blink = blink;
    }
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
    if (pack_too) {
        char v[16];
        fmt_float(v, sizeof(v), fc->pack_v.value, fc->pack_v.value >= 10 ? 1 : 2);
        snprintf(buf, sizeof(buf), "%s%sV", l->rows[0].nparts ? " \xe2\x80\xa2 " : "", v);
        text(&l->rows[0], buf, 0, 0);
    }
    if (!l->rows[0].nparts && !fc_ok) {
        if (fc && fc->status == AIRY_FC_UNSUPPORTED && m && m->fc[0]) {
            snprintf(buf, sizeof(buf), "%s N/A", m->fc);
            text(&l->rows[0], buf, 0, 0);
        } else {
            text(&l->rows[0], "FC N/A", 0, 0);
        }
    }
    l->rows[0].shown = l->rows[0].nparts > 0;
    l->rows[1].shown = true;
    l->rows[1].icon = AIRY_CANOPY_ICON_GOGGLES;
    if (s && s->goggle_temp_decic != AIRY_DIAG_TEMP_UNKNOWN) {
        const int c = s->goggle_temp_decic / 10;
        snprintf(buf, sizeof(buf), "%dC", c);
        text(&l->rows[1], buf, temperature_alert(c), 0);
    }
    if (s && s->input_mv > 500) {
        snprintf(buf, sizeof(buf), "%d.%dV", s->input_mv / 1000, (s->input_mv % 1000) / 100);
        text(&l->rows[1], buf, 0, 16);
    }
    l->rows[1].shown = l->rows[1].nparts > 0;

    /* ---- RIGHT: this flight and the links ----
     * kestrel-gnd has Speed and Distance here; both need a GPS, which a 65 or
     * 75 mm whoop does not have. In their slots: how long this flight is and
     * what it has drawn from the pack. The tracks are the control and the video
     * link, the rows the air unit and the video mode. Only what was received or
     * read is shown, no estimates; what has no reading now is not there. */
    const bool hdzero = s && s->source == AIRY_SRC_HDZERO;
    int slot = 0;
    if (fc_ok && fc->fly_s.have) {
        const int t = (int)fc->fly_s.value;
        snprintf(buf, sizeof(buf), "%d:%02d", t / 60, t % 60);
        figure(&r->figures[slot++], true, buf, "", stale);
    }
    if (fc_ok && fc->mah.have) {        /* without a timer it is the headline */
        fmt_float(buf, sizeof(buf), fc->mah.value, 0);
        figure(&r->figures[slot++], true, buf, "mAh", stale);
    }
    /* No link dB (fpvOS's second small figure): the DM5680 gives an RSSI code
     * without a published scale, so any dB would be invented. The codes are in
     * Diagnostics as RAW. */
    /* The control link, as Betaflight's OSD shows it: its link quality, or the
     * RSSI element (0..99) of a receiver that has no other. */
    if (fc_ok && fc->lq_pct.have)
        track(&r->tracks[0], "RC LQ", true, fc->lq_pct.value / 100.0f, AIRY_CANOPY_SEGS_MAIN, false, stale);
    else if (fc_ok && fc->rssi_pct.have)
        track(&r->tracks[0], "RSSI", true, fc->rssi_pct.value / 99.0f, AIRY_CANOPY_SEGS_MAIN, false, stale);
    /* The video link, 0 worst .. 8 best, under the name of what it is; amber
     * from 3, red from 1 (kestrel-gnd's link warning colours):
     *   DLQ  the receiver's own figure (DM5680), the better of the two: the
     *        goggle shows the better one's picture;
     *   VLQ  else the goggle's: VTX configuration packets it got in a second. */
    int dlq = -1, lost = 0;
    for (int i = 0; hdzero && m && i < 2; i++) {
        /* A receiver that says it has no video now has no quality of it either;
         * what it last reported is not a reading. */
        if (airy_fresh(m->rx[i].valid_at, now) && !m->rx[i].valid) { lost++; continue; }
        if (airy_fresh(m->rx[i].rssi_at, now) && m->rx[i].dlq <= 8 && m->rx[i].dlq > dlq) dlq = m->rx[i].dlq;
    }
    const int vlq = hdzero && lost < 2 && s->vlq >= 0 && s->vlq <= 8 ? s->vlq : -1, q = dlq >= 0 ? dlq : vlq;
    if (q >= 0) {
        track(&r->tracks[1], dlq >= 0 ? "DLQ" : "VLQ", true, q / 8.0f, AIRY_CANOPY_SEGS_THIN, true, false);
        r->tracks[1].link_alert = (uint8_t)(q <= 1 ? 2 : q <= 3 ? 1 : 0);
    }
    /* The channel the goggle is tuned to (not a report of the VTX), the power
     * label as Betaflight's VTX element has it (a name out of the VTX table, no
     * measurement: no "mW"), the VTX's temperature level. */
    r->rows[0].icon = AIRY_CANOPY_ICON_DRONE;
    buf[0] = 0;
    if (hdzero && s->channel[0] && s->channel_mhz > 0) snprintf(buf, sizeof(buf), "%s %dMHz", s->channel, s->channel_mhz);
    else if (hdzero && s->channel[0]) snprintf(buf, sizeof(buf), "%s", s->channel);
    text(&r->rows[0], buf, 0, 0);
    if (fc_ok && fc->have_vtx_pwr) {
        snprintf(buf, sizeof(buf), "%s%s%s", r->rows[0].nparts ? " \xe2\x80\xa2 " : "", fc->vtx_pit ? "" : "PWR ", fc->vtx_pit ? "PIT" : fc->vtx_pwr);
        text(&r->rows[0], buf, 0, 0);
    }
    /* The VTX reports a temperature level 0..8, not degrees, and which
     * degrees a level stands for depends on the VTX model: the level it is. */
    if (hdzero && (s->vtx_temp_raw & 0x80)) {
        const int level = (s->vtx_temp_raw & 0x0F) > 8 ? 8 : s->vtx_temp_raw & 0x0F;
        const bool heat = (s->vtx_temp_raw & 0x40) != 0;      /* it has cut its power */
        if (heat) snprintf(buf, sizeof(buf), "%s%s", r->rows[0].nparts ? " \xe2\x80\xa2 " : "", "HOT");
        else snprintf(buf, sizeof(buf), "%sT%d/8", r->rows[0].nparts ? " \xe2\x80\xa2 " : "", level);
        text(&r->rows[0], buf, heat ? 2 : level == 8 ? 1 : 0, 0);
    }
    r->rows[0].shown = r->rows[0].nparts > 0;
    /* The video row: the camera mode the VTX reported. Rate and latency
     * (kestrel-gnd's rate_line) cannot be measured on this hardware, so they
     * have no place here; Diagnostics says so. */
    r->rows[1].icon = AIRY_CANOPY_ICON_GOGGLES;
    const char *mode = airy_diag_video_mode_name(s ? s->cam_mode : -1);
    if (hdzero && s->cam_reported && mode[0] != 'N') text(&r->rows[1], mode, 0, 0);
    r->rows[1].shown = r->rows[1].nparts > 0;
    /* The right blade's word when the picture is not locked (kestrel: IDLE,
     * the panel dimmed to its idle floor, holding the last readings). */
    if (hdzero && !s->llock) {
        snprintf(r->state, sizeof(r->state), "NO LOCK");
        r->dim = r->rail_dim = 0.5f;
    }
}
