#!/usr/bin/env python3
"""Regression tests for two upstream Ripples UI fixes (AIRYFIRM V0.6.1).

Both functions are compiled from the production sources with small stubs
(no LVGL, no hardware) and run under AddressSanitizer/UBSan when available:

  - page_clock_build_options(): the 300-entry year list overflowed its
    1024-byte buffer and the size_t remainder wrapped, so later snprintf
    calls wrote past the buffer.
  - generate_current_version(): with /mnt/app/version missing it returned
    before writing sys_ver->current, and the Firmware page showed garbage.
"""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def function(path, signature):
    source = (ROOT / path).read_text()
    start = source.index(signature)
    brace = source.index("{", start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


def block(path, start_marker, end_marker):
    source = (ROOT / path).read_text()
    start = source.index(start_marker)
    return source[start:source.index(end_marker, start) + len(end_marker)]


clock_src = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define LOGE(...) ((void)0)
""" + block("src/ui/page_clock.c", "#define MAX_YEARS_DROPDOWN", "} dropdown_list_t;") + """
""" + function("src/ui/page_clock.c", "static void page_clock_build_options(") + r"""
int main(void) {
    /* Canaries on both sides, as in the page's static option array. */
    struct { dropdown_list_t a; dropdown_list_t year; dropdown_list_t b; } opts;
    memset(&opts, 0x5A, sizeof(opts));
    page_clock_build_options(&opts.year, MAX_YEARS_DROPDOWN, 2023, 2026);
    int lines = 1;
    for (const char *p = opts.year.list; *p; p++)
        lines += *p == '\n';
    assert(lines == MAX_YEARS_DROPDOWN);
    assert(strncmp(opts.year.list, "2023\n2024\n", 10) == 0);
    assert(strcmp(opts.year.list + strlen(opts.year.list) - 4, "2322") == 0);
    assert(strcmp(opts.year.entry, "2026") == 0);
    for (size_t i = 0; i < sizeof(opts.b); i++)
        assert(((unsigned char *)&opts.b)[i] == 0x5A);
    /* More entries than fit: truncated cleanly, never past the buffer. */
    memset(&opts, 0x5A, sizeof(opts));
    page_clock_build_options(&opts.year, 1000, 1000, 1);
    assert(strlen(opts.year.list) < sizeof(opts.year.list));
    const char *last = strrchr(opts.year.list, '\n');
    assert(last && strlen(last + 1) == 4); /* no partial entry */
    for (size_t i = 0; i < sizeof(opts.b); i++)
        assert(((unsigned char *)&opts.b)[i] == 0x5A);
    page_clock_build_options(&opts.year, 12, 1, 3);
    assert(strncmp(opts.year.list, "01\n02\n", 6) == 0 && strcmp(opts.year.entry, "3") == 0);
    puts("page_clock_build_options: PASS");
    return 0;
}
"""

version_src = r"""
#include <assert.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define LOGI(...) ((void)0)
#define ADDR_FPGA 0x64
#define CURRENT_VER_MAX (64)
#define COMMIT_VER_MAX  (10)
#define APP_VERSION_DISPLAY_PREFIX "ripples-"
#define APP_VERSION_IDENTITY_SUFFIX "-ripples"
typedef struct { uint8_t rx0, rx1, va, app_major, app_minor, app_patch;
                 char commit[COMMIT_VER_MAX]; char current[CURRENT_VER_MAX]; } sys_version_t;
static struct { uint8_t rx_ver; } rx_status[2] = {{11}, {12}};
static int I2C_Read(int addr, int reg) { (void)addr; (void)reg; return 77; }
""" + function("src/ui/page_version.c", "static void current_version_unknown_app(") + "\n" + \
    function("src/ui/page_version.c", "int generate_current_version(") + r"""
int main(void) {
    sys_version_t v;
    memset(&v, 0xA5, sizeof(v)); /* what an uninitialised stack looks like */
    int r = generate_current_version(&v);
    if (r == 0) {
        puts("generate_current_version: /mnt/app/version exists here; checked format only");
        assert(strncmp(v.current, "app: ", 5) == 0);
        return 0;
    }
    assert(r == -1);
    assert(memchr(v.current, 0, sizeof(v.current)) != NULL);
    assert(strcmp(v.current, "app: N/A rx0: 11 rx1: 12 va: 77") == 0);
    puts("generate_current_version (no /mnt/app/version): PASS");
    return 0;
}
"""


def build_and_run(name, src, tmp):
    c = Path(tmp) / (name + ".c")
    exe = Path(tmp) / name
    c.write_text(src)
    base = ["cc", "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-g", str(c), "-o", str(exe)]
    san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
    if subprocess.run(base[:1] + san + base[1:], capture_output=True).returncode != 0:
        san = []  # toolchain without sanitizers: still run the assertions
    out = subprocess.run(base[:1] + san + base[1:], capture_output=True, text=True)
    if out.returncode != 0:
        print(out.stdout + out.stderr)
        return False
    run = subprocess.run([str(exe)], capture_output=True, text=True)
    print(run.stdout.strip() + (" (ASan/UBSan)" if san else " (no sanitizer)"))
    if run.returncode != 0:
        print(run.stderr)
    return run.returncode == 0


def main():
    with tempfile.TemporaryDirectory() as tmp:
        ok = build_and_run("clock", clock_src, tmp)
        ok = build_and_run("version", version_src, tmp) and ok
    print("PASS test_upstream_ui_fixes" if ok else "FAIL test_upstream_ui_fixes")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
