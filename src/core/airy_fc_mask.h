/* AIRYFIRM V4 phase 5 - which Betaflight OSD cells the full Canopy blanks.
 *
 * The rule is the safe one: only telemetry is blanked (numbers with their
 * symbols, the crosshair...) and the words the Canopy shows itself (the
 * flight mode, DISARMED, the VTX element). Every message - any text of two
 * or more letters, whether this code knows it or not - stays on screen in
 * Betaflight's own glyphs, where Betaflight put it: arming disabled reasons,
 * ESC, GPS Rescue, core temperature, a future release's warnings. It does not
 * depend on the Canopy drawing or blinking anything. "!FS!" and "RESC" (the
 * failsafe and GPS Rescue modes) are messages too.
 *
 * Only the drawing is masked; fc_osd, the grid the FC sends, is never
 * written. Pure C, no LVGL. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "airy_fc_label.h"

/* A letter (either font page: Betaflight may select page 1 for a severity)
 * or the visual beeper's '*'. Lower-case codes are symbols in its font. */
bool airy_fc_is_text(uint16_t cell);

/* hide[r * cols + c] = 1 where the cell may be blanked. Blank cells are 1
 * too, so a number growing into one does not flash; see below for letters. */
void airy_fc_mask_build(const uint16_t *cells, int rows, int cols, uint8_t *hide);
/* The same, and the craft / pilot name elements that names has proven
 * (airy_fc_label.h) are blanked too. names may be NULL. */
void airy_fc_mask_build_named(const uint16_t *cells, int rows, int cols, const airy_fc_labels_t *names, uint8_t *hide);

/* Whether to blank a cell that now holds 'cell' where the mask was built for
 * 'built_for': a letter the mask has not seen there is always drawn, so a new
 * message shows at once, not at the next Canopy refresh. */
static inline bool airy_fc_cell_hidden(uint8_t hide, uint16_t built_for, uint16_t cell) {
    return hide && (cell == built_for || !airy_fc_is_text(cell));
}
