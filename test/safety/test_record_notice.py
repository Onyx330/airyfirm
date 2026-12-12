#!/usr/bin/env python3
"""Exercise the real Record Option notice functions with mock LVGL objects."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = (ROOT / "src/ui/page_record.c").read_text()
COMPILER = os.environ.get("CC") or shutil.which("cc") or shutil.which("gcc")
if not COMPILER:
    local_tcc = Path("F:/AIRYFIRM/tooling/tcc/tcc/tcc.exe")
    COMPILER = str(local_tcc) if local_tcc.is_file() else None


def function(name):
    start = SOURCE.index("static void " + name + "(")
    opening = SOURCE.index("{", start)
    depth = 0
    for pos in range(opening, len(SOURCE)):
        if SOURCE[pos] == "{":
            depth += 1
        elif SOURCE[pos] == "}":
            depth -= 1
            if depth == 0:
                return SOURCE[start : pos + 1]
    raise AssertionError(name)


HARNESS = r'''
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
typedef struct _lv_timer_t { int paused, resets, resumes; } lv_timer_t;
typedef struct { char text[32]; unsigned color; } lv_obj_t;
typedef struct { lv_obj_t *label; } btn_group_t;
static lv_timer_t timer = {1, 0, 0};
static lv_timer_t *rec_mode_notice_timer = &timer;
static lv_obj_t label;
static btn_group_t btn_group_airyfirm_mode = {&label};
static bool stop_delay_focused, vbr_quality_focused, vbr_max_qp_focused;
#define AIRY_REC_MODE_LABEL "AIRY Rec Mode"
#define AIRY_REC_MODE_UNAVAIL "Unavailable"
#define AIRY_REC_MODE_NOTICE_HEX 0xFFB000u
#define TEXT_COLOR_DEFAULT 0xFFFFFFu
static unsigned lv_color_hex(unsigned v) { return v; }
static void lv_timer_pause(lv_timer_t *t) { t->paused = 1; }
static void lv_timer_reset(lv_timer_t *t) { t->resets++; }
static void lv_timer_resume(lv_timer_t *t) { t->paused = 0; t->resumes++; }
static void lv_label_set_text(lv_obj_t *o, const char *s) { strcpy(o->text, s); }
static void lv_obj_set_style_text_color(lv_obj_t *o, unsigned c, int selector) {
    (void)selector; o->color = c;
}
static void page_record_exit_stop_delay(void) { stop_delay_focused = false; }
static void page_record_exit_vbr_quality(void) { vbr_quality_focused = false; }
static void page_record_exit_vbr_max_qp(void) { vbr_max_qp_focused = false; }
/*INSERT*/
int main(void) {
    lv_label_set_text(&label, AIRY_REC_MODE_LABEL);
    for (int i = 0; i < 20; i++) {
        show_rec_mode_unavailable();
        if (timer.paused || strcmp(label.text, AIRY_REC_MODE_UNAVAIL)) return 1;
        page_record_exit();
        if (!timer.paused || strcmp(label.text, AIRY_REC_MODE_LABEL) ||
            label.color != TEXT_COLOR_DEFAULT) {
            fprintf(stderr, "notice survived page exit, iteration %d\n", i);
            return 2;
        }
        /* Advancing 2.5 s must not invoke a paused timer callback. */
        if (!timer.paused) rec_mode_notice_timer_cb(&timer);
        if (strcmp(label.text, AIRY_REC_MODE_LABEL)) return 3;
    }
    show_rec_mode_unavailable();
    rec_mode_notice_timer_cb(&timer);
    if (!timer.paused || strcmp(label.text, AIRY_REC_MODE_LABEL)) return 4;
    return 0;
}
'''


def main():
    assert COMPILER, "no local C compiler"
    bodies = "\n\n".join(function(name) for name in (
        "rec_mode_notice_timer_cb", "show_rec_mode_unavailable", "page_record_exit"))
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "notice.c"
        exe = Path(tmp) / "notice.exe"
        src.write_text(HARNESS.replace("/*INSERT*/", bodies))
        subprocess.run([COMPILER, str(src), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
    print("Record Option notice lifecycle: PASS (20 exits and timer expiry)")


if __name__ == "__main__":
    main()
