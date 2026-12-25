#!/usr/bin/env python3
"""Regression test: a dropdown's list never keeps options that were replaced.

lv_dropdown_open() lends the option text to the label of its list. After
lv_dropdown_set_options() that label still pointed to the freed text, which the
next layout of the screen read (heap-use-after-free under ASan; on the goggle a
possible crash after changing the year or month on the Clock page).

The real LVGL sources of this repository are built and run on a dummy display:
open, close, replace the options, lay the screen out - closed, open, and for the
three ways to change options. lvgl/src/widgets/lv_dropdown.c, list_text_detach().
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os, subprocess, sys, tempfile

ROOT = Path(__file__).resolve().parents[2]
LVGL = ROOT / "lib/lvgl"
TEST = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "lvgl/lvgl.h"
uint32_t time_ms(void) { static uint32_t t; return t += 5; }
static void flush(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *c) { (void)a; (void)c; lv_disp_flush_ready(d); }
static lv_obj_t *dd;
static const char *list_text(void) { return lv_label_get_text(lv_obj_get_child(lv_dropdown_get_list(dd), 0)); }
static void lay_out(void) {     /* what a page change does: every object is measured again */
    lv_obj_mark_layout_as_dirty(lv_obj_get_child(lv_dropdown_get_list(dd), 0));
    lv_obj_refresh_style(lv_dropdown_get_list(dd), LV_PART_ANY, LV_STYLE_PROP_ANY);
    lv_obj_update_layout(lv_scr_act());
    lv_refr_now(NULL);
}
int main(void) {
    static lv_color_t px[320 * 20];
    static lv_disp_draw_buf_t buf;
    static lv_disp_drv_t drv;
    lv_init();
    lv_disp_draw_buf_init(&buf, px, NULL, 320 * 20);
    lv_disp_drv_init(&drv);
    drv.hor_res = 320; drv.ver_res = 240; drv.draw_buf = &buf; drv.flush_cb = flush;
    lv_disp_drv_register(&drv);
    dd = lv_dropdown_create(lv_scr_act());
    lv_dropdown_set_options(dd, "01\n02\n03\n04\n05\n06\n07\n08\n09\n10\n11\n12");
    for (int days = 31; days >= 28; days--) {
        lv_dropdown_open(dd); lay_out(); lv_dropdown_close(dd);
        char t[128] = ""; for (int i = 1; i <= days; i++) sprintf(t + strlen(t), i > 1 ? "\n%02d" : "%02d", i);
        lv_dropdown_set_options(dd, t); lay_out();              /* closed: freed text was read here */
        lv_dropdown_open(dd); assert(!strcmp(list_text(), t));  /* and the new one is what opens */
        t[2] = 0; lv_dropdown_set_options(dd, t); lay_out();    /* replaced while open */
        assert(!strcmp(list_text(), t)); lv_dropdown_close(dd);
    }
    lv_dropdown_open(dd); lv_dropdown_close(dd);
    for (int i = 0; i < 40; i++) { lv_dropdown_add_option(dd, "another option", LV_DROPDOWN_POS_LAST); lay_out(); }
    lv_dropdown_open(dd); lay_out(); assert(strstr(list_text(), "another option"));
    lv_dropdown_set_options_static(dd, "x\ny"); lay_out(); assert(!strcmp(list_text(), "x\ny"));
    lv_dropdown_close(dd); lay_out();
    lv_obj_del(dd);
    puts("dropdown: no list keeps replaced options PASS");
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    (tmp / "t.c").write_text(TEST)
    inc = ["-DEMULATOR_BUILD", "-DHDZBOXPRO", "-I", str(LVGL), "-I", str(LVGL / "lvgl/src"), "-I", str(ROOT / "src"), "-w"]
    san = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    (tmp / "p.c").write_text("int main(void){return 0;}")
    if subprocess.run(["cc", *san, str(tmp / "p.c"), "-o", str(tmp / "p")], capture_output=True).returncode:
        san = []

    def cc(src):
        obj = tmp / (str(src).replace("/", "_") + ".o")
        # what reads the text is instrumented, not the 46 MB of font tables
        flags = san if src.parent.name in ("core", "misc", "widgets", tmp.name) else []
        subprocess.run(["cc", "-g", "-O0", *flags, *inc, "-c", str(src), "-o", str(obj)], check=True)
        return str(obj)

    with ThreadPoolExecutor(min(8, os.cpu_count() or 1)) as pool:
        objs = list(pool.map(cc, [tmp / "t.c", *sorted((LVGL / "lvgl/src").rglob("*.c"))]))
    subprocess.run(["cc", *san, *objs, "-lm", "-o", str(tmp / "t")], check=True)
    run = subprocess.run([str(tmp / "t")], capture_output=True, text=True,
                         env=dict(os.environ, ASAN_OPTIONS="detect_leaks=0", UBSAN_OPTIONS="halt_on_error=0"))
    if run.returncode:
        print(run.stdout + run.stderr[:4000])
        sys.exit("FAIL: exit %d" % run.returncode)
    print(run.stdout.strip().splitlines()[-1] + (" (ASan/UBSan)" if san else " (no sanitizer)"))
