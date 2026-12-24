/* AIRYFIRM V4 - Betaflight's fixed name elements (craft name, pilot name,
 * profile names), so the full Canopy can blank them with the telemetry.
 *
 * The DisplayPort grid carries glyphs and places, never which element drew
 * them. A name cannot be told from a warning by its letters, so it is told by
 * what the element does (osd_elements.c / osd_warnings.c, 4.5.3):
 *   - osdElementCraftName / PilotName draw exactly "CRAFT_NAME" / "PILOT_NAME"
 *     when none is set: those two literals are names at once;
 *   - otherwise the same text stands in the same cells in every frame, from the
 *     first frame of the flight controller's screen on, never blinking and on
 *     the normal font page (warnings have a severity page or blink);
 *   - all warnings and arming reasons come from ONE element. A text that stays
 *     while that element says something elsewhere is another element; so is one
 *     that is there disarmed and is still there, unchanged, when armed.
 * A text is a name only with ALL of the second and ONE of the third, for
 * AIRY_FC_LABEL_MS. A phrase with any word Betaflight warns with never is.
 * Until proven it stays on screen; a changed letter shows at once.
 * Pure C, no LVGL. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define AIRY_FC_LABEL_LEN  24
#define AIRY_FC_LABELS     6
#define AIRY_FC_LABEL_MS   10000   /* unchanged this long */
#define AIRY_FC_LABEL_FROM 5000    /* there within this long of the screen's first frame */

typedef struct {
    uint16_t cells[AIRY_FC_LABEL_LEN];
    uint8_t len;
    int16_t row, col;
    uint64_t since, disarmed_ms, armed_ms, beside_ms;
    bool from_start, proven, stored;
    uint8_t missed;
} airy_fc_label_t;

typedef struct {
    airy_fc_label_t item[AIRY_FC_LABELS];
    airy_fc_label_t learned[AIRY_FC_LABELS];   /* from earlier flights: text and place */
    uint64_t began, last;
    bool dirty;                                /* a new one was proven: store the learned list */
    /* arming, from the "total armed" timer, which runs only while armed */
    float timer; uint64_t timer_at; bool have_timer, moving;
} airy_fc_labels_t;

/* One phrase of a row: tokens at most two blanks apart (as airy_fc_mask.c). */
bool airy_fc_phrase_warns(const uint16_t *t, int n);
/* Feed one flight screen (not a menu or statistics page), a few times a second.
 * disarmed: the DISARMED element is on screen. timer: seconds of the armed timer, <0 none. */
void airy_fc_labels_update(airy_fc_labels_t *l, const uint16_t *cells, int rows, int cols,
                           bool disarmed, float timer, uint64_t now);
/* The flight controller went away: the next screen starts afresh. */
void airy_fc_labels_lost(airy_fc_labels_t *l);
/* Is this phrase a name to be blanked? l may be NULL (the two literals only). */
bool airy_fc_label_is(const airy_fc_labels_t *l, const uint16_t *t, int n, int row, int col);
/* The learned list as text ("row,col,HEX;...") and back; false when malformed. */
void airy_fc_labels_save(const airy_fc_labels_t *l, char *out, size_t n);
bool airy_fc_labels_load(airy_fc_labels_t *l, const char *text);
