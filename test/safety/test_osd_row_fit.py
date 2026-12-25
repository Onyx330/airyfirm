#!/usr/bin/env python3
"""AIRYFIRM V0.6.1 regression test: BoxPro OSD submenu rows are readable.

For every option row built with create_btn_group_item() in src/ui/page_osd.c it
checks, with the real glyph advances of lv_font_montserrat_18 (UI_PAGE_TEXT_FONT
on BoxPro) and the BoxPro UI_OSD_COLS template:

  * a row label never runs under the selection arrow of the first option,
  * an option text never runs under the selection arrow of the next option,
  * the last option of a row ends inside the 780 px page (no clipping).

Geometry that is not a template value was measured on the V0.6 / V0.6.1 BoxPro
emulator screenshots (OSD submenu) and is calibrated by the self-check below:
the V0.6 template must reproduce the two overlaps the V0.6 stability test
reported ("Standard" and "Bottom L" under the next arrow), and the first V0.6.1
template (106, 152, 106, 120, 120, 100) must reproduce the clipped "Bottom R".
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

PAD_COLUMN = 7      # grid column gap of the page container
TEXT_OFFSET = 50    # option text start inside its grid column
ARROW_LEAD = 27     # visible arrow left edge -> option text start
PAGE_RIGHT = 753    # page clip edge, measured from the start of column 0
MIN_GAP = 4         # pixels of clear space required


def font_widths():
    src = (ROOT / "lib/lvgl/lvgl/src/font/lv_font_montserrat_18.c").read_text(encoding="utf-8")
    adv = [int(x) for x in re.findall(r"\{\.bitmap_index = \d+, \.adv_w = (\d+)", src)]
    assert len(adv) > 96, "glyph table not found"
    return lambda text: sum(adv[ord(c) - 32 + 1] for c in text) / 16.0


def boxpro_cols():
    ui = (ROOT / "conf/ui.h").read_text(encoding="utf-8")
    sect = ui[ui.index("#elif defined HDZBOXPRO"):]
    m = re.search(r"#define UI_OSD_COLS\s+([\d,\s]+)LV_GRID_TEMPLATE_LAST", sect)
    return [int(x) for x in m.group(1).replace(" ", "").strip(",").split(",")]


def osd_rows():
    src = (ROOT / "src/ui/page_osd.c").read_text(encoding="utf-8")
    rows = []
    for m in re.finditer(r'create_btn_group_item\(&\w+, cont, (\d), ([^,]+), ([^,]+), ([^,]+), ([^,]+), ([^,]+), \w+\);', src):
        count = int(m.group(1))
        texts = []
        for raw in m.groups()[1:]:
            s = re.search(r'"([^"]*)"', raw)
            texts.append(s.group(1) if s else "buf")
        label = texts[0]
        if label == "buf":
            label = "OSD Mode"        # snprintf(buf, "%s", _lang("OSD Mode")): longest variant
        opts = texts[1:1 + count]
        rows.append((label, opts))
    assert len(rows) >= 6, rows
    # The four corners are on two lines of two, each option two columns wide
    # (page_osd_create_corners): as the rows "Top" and "Bottom" of that shape.
    corners = [r for r in rows if r[0] == "Diag Position"]
    assert len(corners) == 1 and corners[0][1] == ["Top Left", "Top Right", "Bottom Left", "Bottom Right"], corners
    rows.remove(corners[0])
    return rows, corners[0]


def problems(cols, rows, width):
    out = []
    c0, c1 = cols[0], cols[1]
    for label, opts in rows:
        # label starts at column 1; the first option's arrow sits ARROW_LEAD before its text
        first_text = c1 + PAD_COLUMN + TEXT_OFFSET
        if width(label) + MIN_GAP > first_text - ARROW_LEAD:
            out.append(f"label '{label}' under first arrow")
        for i in range(len(opts) - 1):
            ck = cols[2 + i]
            if width(opts[i]) + MIN_GAP > ck + PAD_COLUMN - ARROW_LEAD:
                out.append(f"'{opts[i]}' under arrow of '{opts[i + 1]}'")
        last = len(opts) - 1
        start = sum(cols[:2 + last]) + (2 + last) * PAD_COLUMN + TEXT_OFFSET
        if start + width(opts[last]) + MIN_GAP > PAGE_RIGHT:
            out.append(f"'{opts[last]}' clipped at the page edge")
    return out


def corner_problems(cols, row, width):
    out = []
    at = lambda c: sum(cols[:c]) + c * PAD_COLUMN + TEXT_OFFSET
    if width(row[0]) + MIN_GAP > cols[1] + PAD_COLUMN + TEXT_OFFSET - ARROW_LEAD: out.append("label under the first arrow")
    for i in (0, 2):
        if at(2) + width(row[1][i]) + MIN_GAP > at(4) - ARROW_LEAD: out.append(f"'{row[1][i]}' under the next arrow")
        if at(4) + width(row[1][i + 1]) + MIN_GAP > PAGE_RIGHT: out.append(f"'{row[1][i + 1]}' clipped")
    return out


def main():
    width = font_widths()
    now, corners = osd_rows()
    one_line = ("Diag Position", ["Top L", "Top R", "Bottom L", "Bottom R"])    # as it was in V0.6
    v06_rows = [(l.replace("Diag Detail", "Diagnostics Detail").replace("Diag Position", "Diagnostics Position"), o)
                for l, o in now + [one_line]]
    calib = problems([106, 152, 106, 100, 100, 100], v06_rows, width)
    assert "'Standard' under arrow of 'Advanced'" in calib, calib
    assert "'Bottom L' under arrow of 'Bottom R'" in calib, calib
    first = problems([106, 152, 106, 120, 120, 100], v06_rows, width)
    assert "'Bottom R' clipped at the page edge" in first, first
    print("calibration: V0.6 template ->", calib)
    print("calibration: first V0.6.1 template ->", first)

    cols, rows = boxpro_cols(), now
    found = problems(cols, rows, width) + corner_problems(cols, corners, width)
    assert problems(cols, [corners], width), "the full names would not fit on one line"
    print("BoxPro UI_OSD_COLS", cols, "rows", len(rows), "->", found or "no overlap, no clipping")
    if found:
        print("FAIL")
        return 1
    print("PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
