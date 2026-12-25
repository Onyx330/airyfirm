#include "core/airy_diag.h"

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

int airy_diag_goggle_temp(int raw) {
    /* V0.6 printed the driver's -1 error result as "GOGGLE 0.1C" (AF-03). */
    if (raw == AIRY_DIAG_SENSOR_READ_ERROR || raw < -400 || raw > 1500)
        return AIRY_DIAG_TEMP_UNKNOWN;
    return raw;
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

static bool in_keepout(int left, int right, int screen_h, int x, int y, int w, int h) {
    const int kx0 = left + (right - left) * AIRY_DIAG_KEEPOUT_PCT / 100;
    const int kx1 = right - (kx0 - left);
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
        /* Left or right as chosen comes first: a panel that goes up or down
         * along its side is still where the user put it. */
        const int mid = (left + right) / 2;
        const bool want_right = pos == AIRY_DIAG_POS_TOP_RIGHT || pos == AIRY_DIAG_POS_BOTTOM_RIGHT;
#define OTHER_SIDE(px) (((px) + box_w / 2 >= mid) != want_right)
        /* Stay put while the current spot is free: no jumping between
         * equally good spots as FC glyphs blink. */
        const bool cur_ok = have_cur && cur_x >= xmin && cur_x <= xmax && cur_y >= ymin && cur_y <= ymax &&
                            !in_keepout(left, right, screen_h, cur_x, cur_y, box_w, box_h) &&
                            airy_diag_fc_overlap(grid, cur_x, cur_y, box_w, box_h) == 0;
        if (cur_ok && !OTHER_SIDE(cur_x)) {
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
                    if (!in_keepout(left, right, screen_h, cx, cy, box_w, box_h) &&
                        airy_diag_fc_overlap(grid, cx, cy, box_w, box_h) == 0) {
                        const long d = (long)iabs(cx - ox) + iabs(cy - oy) + (OTHER_SIDE(cx) ? 10000 : 0);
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
            if (cur_ok && best >= 10000) { /* nothing on its side now: no jump on the other */
                bx = cur_x;
                by = cur_y;
            }
            if (best >= 0)
                result = AIRY_PLACE_MOVED;
        }
#undef OTHER_SIDE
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
