#!/usr/bin/env python3
"""Compile the real setting.ini OSD position loader against mock INI values."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = (ROOT / "src/core/settings.c").read_text()
COMPILER = os.environ.get("CC") or shutil.which("cc") or shutil.which("gcc")
if not COMPILER:
    tcc = Path("F:/AIRYFIRM/tooling/tcc/tcc/tcc.exe")
    COMPILER = str(tcc) if tcc.is_file() else None


def function(signature):
    start = SOURCE.index(signature)
    opening = SOURCE.index("{", start)
    depth = 0
    for pos in range(opening, len(SOURCE)):
        depth += (SOURCE[pos] == "{") - (SOURCE[pos] == "}")
        if depth == 0:
            return SOURCE[start : pos + 1]
    raise AssertionError(signature)


HARNESS = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#undef assert
#define assert(cond) do { if (!(cond)) { fprintf(stderr, "FAIL: %s\n", #cond); return 1; } } while (0)
#define SETTING_INI "setting.ini"
typedef struct { int x, y; } point_t;
typedef struct { point_t mode_4_3, mode_16_9; } positions_t;
typedef struct { bool show; positions_t position; } setting_osd_goggle_element_t;
static long values[4];
static bool settings_get_bool(char *s, char *k, bool d) { (void)s; (void)k; return d; }
static long ini_getl(const char *s, const char *key, long d, const char *file) {
    (void)s; (void)d; (void)file;
    int i = strstr(key, "16_9") ? 2 : 0;
    return values[i + (key[strlen(key)-1] == 'y')];
}
/*INSERT*/
int main(void) {
    const setting_osd_goggle_element_t defaults = {true, {{42, 43}, {44, 45}}};
    setting_osd_goggle_element_t got;
    values[0] = -1; values[1] = 99999;
    values[2] = 720; values[3] = -99999;
    settings_load_osd_element(&got, "battery_voltage", &defaults);
    assert(got.position.mode_4_3.x == 42);
    assert(got.position.mode_4_3.y == 43);
    assert(got.position.mode_16_9.x == 720);
    assert(got.position.mode_16_9.y == 45);
    values[0] = 0; values[1] = 400; values[2] = 1200; values[3] = 700;
    settings_load_osd_element(&got, "battery_voltage", &defaults);
    assert(got.position.mode_4_3.x == 0 && got.position.mode_4_3.y == 400);
    assert(got.position.mode_16_9.x == 1200 && got.position.mode_16_9.y == 700);
    puts("setting.ini OSD coordinates: PASS");
    return 0;
}
'''


def main():
    assert COMPILER, "no local C compiler"
    helper = (function("static int settings_osd_coord_or_default(") + "\n") \
        if "static int settings_osd_coord_or_default(" in SOURCE else ""
    body = helper + function("static void settings_load_osd_element(")
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "coords.c"
        exe = Path(tmp) / "coords.exe"
        src.write_text(HARNESS.replace("/*INSERT*/", body))
        subprocess.run([COMPILER, str(src), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    main()
