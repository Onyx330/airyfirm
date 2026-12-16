#include "core/airy_diag.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

void airy_diag_snapshot_init(airy_diag_snapshot_t *s) {
    memset(s, 0, sizeof(*s));
    s->source = AIRY_SRC_OTHER;
    s->vlq = -1;
    s->bw_narrow = -1;
    s->cam_mode = -1;
    s->analog_rssi_mv = -1;
    s->goggle_temp_decic = AIRY_DIAG_TEMP_UNKNOWN;
    s->fan_level = -1;
    s->input_mv = -1;
    s->bitrate_scale = -1;
    s->sd_free_mb = -1;
}

/* Matches video_resolution_t in core/msp_displayport.h. */
const char *airy_diag_video_mode_name(int cam_mode) {
    static const char *const names[] = {
        "720p50", "720p60", "720p30", "540p90", "540p60",
        "960x720p60", "540p90 crop", "1080p30", "1080p24",
    };
    if (cam_mode < 0 || cam_mode >= (int)(sizeof(names) / sizeof(names[0])))
        return "N/A";
    return names[cam_mode];
}

typedef struct {
    char *out;
    size_t size;
    size_t len;
    int lines;
} wbuf_t;

static void line(wbuf_t *w, const char *fmt, ...) {
    if (w->len + 1 >= w->size)
        return;
    if (w->lines > 0) {
        w->out[w->len++] = '\n';
        w->out[w->len] = '\0';
    }
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(w->out + w->len, w->size - w->len, fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    w->len += (size_t)n;
    if (w->len >= w->size)
        w->len = w->size - 1;
    w->lines++;
}

static bool hdzero_link(const airy_diag_snapshot_t *s) {
    return s->rx_valid[0] || s->rx_valid[1];
}

static void fmt_vlq(const airy_diag_snapshot_t *s, char *b, size_t n) {
    if (!hdzero_link(s) || s->vlq < 0 || s->vlq > 8)
        snprintf(b, n, "VLQ N/A");
    else
        snprintf(b, n, "VLQ %d/8", s->vlq);
}

static void fmt_vtx_temp(const airy_diag_snapshot_t *s, char *b, size_t n) {
    int lvl = s->vtx_temp_raw & 0x0F;
    if (!(s->vtx_temp_raw & 0x80) || !hdzero_link(s))
        snprintf(b, n, "VTX TEMP N/A");
    else {
        if (lvl < 1)
            lvl = 1; /* same clamp as the native VtxTemp icon */
        if (lvl > 8)
            lvl = 8;
        snprintf(b, n, "VTX TEMP L%d/8", lvl);
    }
}

int airy_diag_goggle_temp(int raw) {
    /* V0.6 printed the driver's -1 error result as "GOGGLE 0.1C" (AF-03). */
    if (raw == AIRY_DIAG_SENSOR_READ_ERROR || raw < -400 || raw > 1500)
        return AIRY_DIAG_TEMP_UNKNOWN;
    return raw;
}

static void fmt_temp(const airy_diag_snapshot_t *s, char *b, size_t n) {
    const int t = s->goggle_temp_decic;
    if (t == AIRY_DIAG_TEMP_UNKNOWN || t < -400 || t > 1500) {
        snprintf(b, n, "GOGGLE N/A");
        return;
    }
    /* Format the magnitude and the sign separately: t / 10 truncates toward
     * zero, which dropped the sign for -0.9 .. -0.1 C. */
    const int mag = t < 0 ? -t : t;
    snprintf(b, n, "GOGGLE %s%d.%dC%s", t < 0 ? "-" : "", mag / 10, mag % 10,
             s->overheat ? " HOT" : "");
}

static void fmt_input(const airy_diag_snapshot_t *s, char *b, size_t n) {
    if (s->input_mv <= 0 || s->input_mv > 40000)
        snprintf(b, n, "IN N/A");
    else
        snprintf(b, n, "IN %d.%02dV", s->input_mv / 1000, (s->input_mv % 1000) / 10);
}

static void fmt_fan(const airy_diag_snapshot_t *s, char *b, size_t n) {
    if (s->fan_level < 0 || s->fan_level > 10)
        snprintf(b, n, "FAN N/A");
    else
        snprintf(b, n, "FAN LVL %d", s->fan_level);
}

static const char *bitrate_name(int scale) {
    switch (scale) {
    case 0: return "DVR BR Normal"; /* setting_record_bitrate_scale_t, not a measurement */
    case 1: return "DVR BR Half";
    case 2: return "DVR BR Quarter";
    case 3: return "DVR BR High";
    case 4: return "DVR BR Max";
    default: return "N/A";
    }
}

int airy_diag_format(const airy_diag_snapshot_t *s, airy_diag_level_t level,
                     char *out, size_t out_size) {
    if (!out || out_size == 0)
        return 0;
    out[0] = '\0';
    if (!s)
        return 0;
    wbuf_t w = {out, out_size, 0, 0};
    char a[32], b[32], c[32], d[32];
    const bool hdz = s->source == AIRY_SRC_HDZERO;
    const bool analog = s->source == AIRY_SRC_ANALOG;

    /* Compact: three essentials. Analog has none of the HDZero values. */
    if (hdz) {
        fmt_vlq(s, a, sizeof(a));
        fmt_vtx_temp(s, b, sizeof(b));
        line(&w, "%s | %s | LLOCK %s", a, b, s->llock ? "ON" : "OFF");
    } else if (analog) {
        if (s->analog_rssi_mv >= 0)
            line(&w, "ANALOG RSSI %dmV raw", s->analog_rssi_mv);
        else
            line(&w, "ANALOG RSSI N/A");
    } else {
        line(&w, "%s", s->source == AIRY_SRC_HDMI_IN ? "HDMI IN" : s->source == AIRY_SRC_AV_IN ? "AV IN" : "NO SOURCE");
    }
    if (level == AIRY_DIAG_COMPACT)
        return w.lines;

    /* Standard: secondary information. */
    if (hdz) {
        line(&w, "ANT RAW %u %u %u %u", s->rx_rssi[0], s->rx_rssi[1], s->rx_rssi[2], s->rx_rssi[3]);
        line(&w, "CH %s | %s", s->channel[0] ? s->channel : "N/A",
             s->bw_narrow < 0 ? "BW N/A" : s->bw_narrow ? "NARROW" : "WIDE");
    } else if (analog) {
        line(&w, "CH %s", s->channel[0] ? s->channel : "N/A");
    }
    fmt_temp(s, a, sizeof(a));
    fmt_fan(s, b, sizeof(b));
    fmt_input(s, c, sizeof(c));
    line(&w, "%s | %s | %s", a, b, c);
    if (level == AIRY_DIAG_STANDARD)
        return w.lines;

    /* Advanced: raw detail. */
    if (hdz) {
        /* DM5680 status/OSD packets expose no video-payload byte counter.
         * Neither link quality, SetBR's mode nor VENC output measures RX Mbps. */
        line(&w, "RX Mbps N/A (no counter)");
        line(&w, "RX0 %s RX1 %s | STAT 0x%02X", s->rx_valid[0] ? "OK" : "--",
             s->rx_valid[1] ? "OK" : "--", s->rx_stat);
        /* Only a mode the VTX actually reported over a live link; before the
         * first configuration packet camera_video holds a compile-time
         * default, which V0.6 labelled "(VTX reported)" (AF-08). */
        const char *mode = airy_diag_video_mode_name(s->cam_mode);
        if (!s->cam_reported || !hdzero_link(s) || mode[0] == 'N')
            line(&w, "VIDEO N/A");
        else
            line(&w, "VIDEO %s%s (VTX reported)", mode, s->cam_43 ? " 4:3" : "");
        snprintf(d, sizeof(d), "%s", (s->vtx_temp_raw & 0x80) ? "valid" : "n/a");
        line(&w, "VTX TEMP RAW 0x%02X (%s)", s->vtx_temp_raw, d);
    }
    if (!s->sd_ready)
        line(&w, "REC %s | SD NOT READY", s->rec_active ? "ON" : "OFF");
    else if (s->sd_free_mb >= 0)
        line(&w, "REC %s %s %s | SD FREE %ldMB", s->rec_active ? "ON" : "OFF",
             s->rec_ts ? "TS" : "MP4", bitrate_name(s->bitrate_scale), s->sd_free_mb);
    else
        line(&w, "REC %s %s %s | SD FREE N/A", s->rec_active ? "ON" : "OFF",
             s->rec_ts ? "TS" : "MP4", bitrate_name(s->bitrate_scale));
    return w.lines;
}

void airy_diag_origin(airy_diag_pos_t pos, int screen_w, int screen_h, bool is_43,
                      int box_w, int box_h, int *x, int *y) {
    int left = 0, right = screen_w;
    if (is_43) {
        int pic_w = screen_h * 4 / 3;
        if (pic_w < screen_w) {
            left = (screen_w - pic_w) / 2;
            right = left + pic_w;
        }
    }
    int px, py;
    switch (pos) {
    case AIRY_DIAG_POS_TOP_LEFT:
        px = left + AIRY_DIAG_MARGIN_X;
        py = AIRY_DIAG_MARGIN_TOP;
        break;
    case AIRY_DIAG_POS_BOTTOM_LEFT:
        px = left + AIRY_DIAG_MARGIN_X;
        py = screen_h - AIRY_DIAG_MARGIN_BOTTOM - box_h;
        break;
    case AIRY_DIAG_POS_BOTTOM_RIGHT:
        px = right - AIRY_DIAG_MARGIN_X - box_w;
        py = screen_h - AIRY_DIAG_MARGIN_BOTTOM - box_h;
        break;
    case AIRY_DIAG_POS_TOP_RIGHT:
    default:
        px = right - AIRY_DIAG_MARGIN_X - box_w;
        py = AIRY_DIAG_MARGIN_TOP;
        break;
    }
    /* Clamp to the screen with a minimum 4 px margin. */
    if (px + box_w > screen_w - 4)
        px = screen_w - 4 - box_w;
    if (py + box_h > screen_h - 4)
        py = screen_h - 4 - box_h;
    if (px < 4)
        px = 4;
    if (py < 4)
        py = 4;
    if (x)
        *x = px;
    if (y)
        *y = py;
}

int airy_diag_fc_overlap(const airy_fc_grid_t *g, int x, int y, int w, int h) {
    if (!g || !g->cells || g->rows <= 0 || g->cols <= 0 || g->cell_w <= 0 ||
        g->cell_h <= 0 || w <= 0 || h <= 0)
        return 0;
    /* Cells whose rectangle [off + i*cell, off + (i+1)*cell) meets the box. */
    int c0 = (x - g->off_x) / g->cell_w - 1;
    int c1 = (x + w - 1 - g->off_x) / g->cell_w + 1;
    int r0 = (y - g->off_y) / g->cell_h - 1;
    int r1 = (y + h - 1 - g->off_y) / g->cell_h + 1;
    if (c0 < 0)
        c0 = 0;
    if (r0 < 0)
        r0 = 0;
    if (c1 > g->cols - 1)
        c1 = g->cols - 1;
    if (r1 > g->rows - 1)
        r1 = g->rows - 1;
    int n = 0;
    for (int r = r0; r <= r1; r++) {
        const int cy = g->off_y + r * g->cell_h;
        if (cy + g->cell_h <= y || cy >= y + h)
            continue;
        for (int c = c0; c <= c1; c++) {
            const int cx = g->off_x + c * g->cell_w;
            if (cx + g->cell_w <= x || cx >= x + w)
                continue;
            const uint16_t ch = g->cells[r * g->cols + c];
            if (ch != 0x00 && ch != 0x20)
                n++;
        }
    }
    return n;
}

static bool in_keepout(int screen_w, int screen_h, int x, int y, int w, int h) {
    const int kx0 = screen_w * AIRY_DIAG_KEEPOUT_PCT / 100;
    const int kx1 = screen_w - kx0;
    const int ky0 = screen_h * AIRY_DIAG_KEEPOUT_PCT / 100;
    const int ky1 = screen_h - ky0;
    return x < kx1 && x + w > kx0 && y < ky1 && y + h > ky0;
}

static int iabs(int v) {
    return v < 0 ? -v : v;
}

airy_place_t airy_diag_place(airy_diag_pos_t pos, int screen_w, int screen_h, bool is_43,
                             int box_w, int box_h, const airy_fc_grid_t *grid,
                             bool have_cur, int cur_x, int cur_y, int *x, int *y) {
    int ox, oy;
    airy_diag_origin(pos, screen_w, screen_h, is_43, box_w, box_h, &ox, &oy);
    airy_place_t result = AIRY_PLACE_PREFERRED;
    int bx = ox, by = oy;

    if (airy_diag_fc_overlap(grid, ox, oy, box_w, box_h) != 0) {
        int left = 0, right = screen_w;
        if (is_43) {
            int pic_w = screen_h * 4 / 3;
            if (pic_w < screen_w) {
                left = (screen_w - pic_w) / 2;
                right = left + pic_w;
            }
        }
        const int xmin = left + AIRY_DIAG_MARGIN_X;
        const int xmax = right - AIRY_DIAG_MARGIN_X - box_w;
        const int ymin = AIRY_DIAG_MARGIN_TOP;
        const int ymax = screen_h - AIRY_DIAG_MARGIN_BOTTOM - box_h;
        const int step_x = grid->cell_w > 0 ? grid->cell_w : 8;
        const int step_y = grid->cell_h > 1 ? grid->cell_h / 2 : 8;

        result = AIRY_PLACE_NONE;
        /* Stay put while the current spot is free: no jumping between
         * equally good spots as FC glyphs blink. */
        if (have_cur && cur_x >= xmin && cur_x <= xmax && cur_y >= ymin && cur_y <= ymax &&
            !in_keepout(screen_w, screen_h, cur_x, cur_y, box_w, box_h) &&
            airy_diag_fc_overlap(grid, cur_x, cur_y, box_w, box_h) == 0) {
            bx = cur_x;
            by = cur_y;
            result = AIRY_PLACE_MOVED;
        } else if (xmin <= xmax && ymin <= ymax) {
            long best = -1;
            /* Include the exact band edges so the corners stay candidates. */
            for (int cy = ymin;; cy += step_y) {
                if (cy > ymax)
                    cy = ymax;
                for (int cx = xmin;; cx += step_x) {
                    if (cx > xmax)
                        cx = xmax;
                    if (!in_keepout(screen_w, screen_h, cx, cy, box_w, box_h) &&
                        airy_diag_fc_overlap(grid, cx, cy, box_w, box_h) == 0) {
                        const long d = (long)iabs(cx - ox) + iabs(cy - oy);
                        if (best < 0 || d < best) {
                            best = d;
                            bx = cx;
                            by = cy;
                        }
                    }
                    if (cx == xmax)
                        break;
                }
                if (cy == ymax)
                    break;
            }
            if (best >= 0)
                result = AIRY_PLACE_MOVED;
        }
        if (result == AIRY_PLACE_NONE) {
            bx = ox;
            by = oy;
        }
    }
    if (x)
        *x = bx;
    if (y)
        *y = by;
    return result;
}

bool airy_diag_due(bool enabled, uint32_t now_ms, uint32_t *last_ms) {
    if (!enabled || !last_ms)
        return false;
    if (*last_ms != 0 && (uint32_t)(now_ms - *last_ms) < AIRY_DIAG_UPDATE_MS)
        return false;
    *last_ms = now_ms ? now_ms : 1;
    return true;
}
