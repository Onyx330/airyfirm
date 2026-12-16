/* SPDX-License-Identifier: GPL-3.0-only */
#include "airy_canopy_bind.h"
#include <stdio.h>
#include <string.h>

static void figure(airy_canopy_figure_t *f, bool known, const char *value, const char *unit, bool stale) {
    f->shown = true;
    f->known = known;
    snprintf(f->value, sizeof(f->value), "%s", known ? value : "--");
    snprintf(f->unit, sizeof(f->unit), "%s", known ? unit : "");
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
    snprintf(p->text, sizeof(p->text), "%s", s);
}

/* ui/canopy.hpp temperature_alert: amber from 70 C, red from 85 C. */
static int temperature_alert(int c) { return c >= 85 ? 2 : c >= 70 ? 1 : 0; }

void airy_canopy_bind(const airy_diag_snapshot_t *s, const airy_metrics_t *m, uint64_t now,
                      airy_canopy_panel_t *l, airy_canopy_panel_t *r) {
    airy_canopy_panel_init(l);
    airy_canopy_panel_init(r);
    char buf[48];

    /* ---- LEFT: the aircraft ---- */
    figure(&l->figures[0], false, "", "V", true);
    track(&l->tracks[0], "CELL", false, 0, AIRY_CANOPY_SEGS_MAIN, false, true);
    track(&l->tracks[1], "SAG", false, 0, AIRY_CANOPY_SEGS_MAIN, true, true);
    /* No arm state is read: no word (ui: "never assert an arm state we did not read"). */
    l->recording = s && s->rec_active;
    l->rec_dot = (now / 500) % 2 == 0;
    l->rows[0].shown = true;
    l->rows[0].icon = AIRY_CANOPY_ICON_DRONE;
    if (m && m->fc[0] && m->config_at) text(&l->rows[0], m->fc, 0, 0);
    else text(&l->rows[0], "FC --", 0, 0);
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

    /* ---- RIGHT: the links ---- */
    const bool hdzero = s && s->source == AIRY_SRC_HDZERO;
    int dlq = -1;
    if (hdzero && m && airy_fresh(m->rx[0].rssi_at, now) && airy_fresh(m->rx[1].rssi_at, now)) {
        dlq = m->rx[0].dlq < m->rx[1].dlq ? m->rx[0].dlq : m->rx[1].dlq;
        if (dlq > 100) dlq = -1;
    }
    const int vlq = hdzero && s->vlq >= 0 && s->vlq <= 8 ? s->vlq : -1;
    snprintf(buf, sizeof(buf), "%d", dlq);
    figure(&r->figures[0], dlq >= 0, buf, "LQ", false);
    snprintf(buf, sizeof(buf), "%d", vlq);
    figure(&r->figures[1], vlq >= 0, buf, "/8", false);
    track(&r->tracks[0], dlq >= 0 ? "DLQ" : "DLQ --", dlq >= 0, dlq / 100.0f, AIRY_CANOPY_SEGS_MAIN, false, false);
    track(&r->tracks[1], "VLQ", vlq >= 0, vlq / 8.0f, AIRY_CANOPY_SEGS_THIN, true, false);
    r->rows[0].shown = true;
    r->rows[0].icon = AIRY_CANOPY_ICON_DRONE;
    if (hdzero && s->channel[0]) {
        if (s->channel_mhz > 0) snprintf(buf, sizeof(buf), "VTX %s %dMHz", s->channel, s->channel_mhz);
        else snprintf(buf, sizeof(buf), "VTX %s", s->channel);
        text(&r->rows[0], buf, 0, 0);
        if (s->bw_narrow >= 0) text(&r->rows[0], s->bw_narrow ? " \xe2\x80\xa2 NARROW" : " \xe2\x80\xa2 WIDE", 0, 0);
    } else {
        text(&r->rows[0], "VTX --", 0, 0);
    }
    /* Rate, latency, mode, as kestrel-gnd's rate_line words them. No
     * validated video byte counter or latency measurement exists here. */
    r->rows[1].shown = true;
    r->rows[1].icon = AIRY_CANOPY_ICON_GOGGLES;
    const char *mode = airy_diag_video_mode_name(s ? s->cam_mode : -1);
    const bool mode_known = hdzero && s->cam_reported && mode[0] != 'N';
    snprintf(buf, sizeof(buf), "-- \xe2\x80\xa2 -- \xe2\x80\xa2 %s", mode_known ? mode : "--");
    text(&r->rows[1], buf, 0, 0);
    /* The right blade's word when the picture is not locked (kestrel: IDLE,
     * the panel dimmed to its idle floor, holding the last readings). */
    if (hdzero && !s->llock) {
        snprintf(r->state, sizeof(r->state), "IDLE");
        r->dim = r->rail_dim = 0.5f;
    }
}
