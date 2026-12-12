#!/usr/bin/env python3
"""Static LVGL grid bounds check for every settings page (AIRYFIRM V0.6.1).

LVGL 8 does not bounds-check grid cells: a child whose row_pos + row_span
exceeds the page's row template makes lv_grid.c item_repos() read past the
end of its track arrays (heap-buffer-overflow under ASan). This test resolves
every lv_obj_set_grid_cell() row in src/ui/*.c that it can evaluate (integer
literals, enum constants of the same file, and #defines) and checks it
against the row template of that page for every target in conf/ui.h
(HDZGOGGLE/HDZGOGGLE2 and HDZBOXPRO).

Regression for:
  - AIRYFIRM: Record Option note (ROW_RECORD_NOTE + span 2 > UI_RECORD_ROWS)
  - Ripples:  WiFi Module and Analog RSSI notes (row 7 + span 2 > 8 rows)
"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
UI_H = (ROOT / "conf/ui.h").read_text()


def target_sections():
    """Return {target: text} for the target branches of conf/ui.h."""
    lines = UI_H.splitlines()
    start_goggle = next(i for i, l in enumerate(lines) if l.startswith("#if defined(HDZGOGGLE)"))
    start_boxpro = next(i for i, l in enumerate(lines) if l.startswith("#elif defined HDZBOXPRO"))
    end_boxpro = next(i for i, l in enumerate(lines) if i > start_boxpro and l.startswith("#else"))
    return {
        "goggle": "\n".join(lines[start_goggle:start_boxpro]),
        "boxpro": "\n".join(lines[start_boxpro:end_boxpro]),
    }


def track_count(section, macro):
    m = re.search(r"#define\s+%s\s+([^\n]*)" % re.escape(macro), section)
    if not m:
        return None
    body = m.group(1).split("//")[0]
    items = [x.strip() for x in body.split(",") if x.strip()]
    assert items[-1] == "LV_GRID_TEMPLATE_LAST", (macro, items)
    return len(items) - 1


def enum_values(src):
    values = {}
    for body in re.findall(r"enum\s*\w*\s*\{(.*?)\}", src, flags=re.S):
        body = re.sub(r"//[^\n]*|/\*.*?\*/", "", body, flags=re.S)
        nxt = 0
        for item in [x.strip() for x in body.split(",") if x.strip()]:
            if "=" in item:
                name, expr = [x.strip() for x in item.split("=", 1)]
                val = evaluate(expr, values)
                if val is None:
                    continue
                nxt = val
            else:
                name = item
            values[name] = nxt
            nxt += 1
    return values


def defines(src):
    values = {}
    for name, expr in re.findall(r"^#define\s+(\w+)\s+([^\n/]+)", src, flags=re.M):
        val = evaluate(expr.strip(), values)
        if val is not None:
            values[name] = val
    return values


def evaluate(expr, names):
    expr = expr.strip()
    if not re.fullmatch(r"[\w\s+\-*()]+", expr):
        return None
    tokens = re.findall(r"[A-Za-z_]\w*", expr)
    if any(t not in names for t in tokens):
        return None
    try:
        return int(eval(expr, {"__builtins__": {}}, dict(names)))
    except Exception:
        return None


def split_args(call_args):
    args, depth, cur = [], 0, ""
    for ch in call_args:
        if ch == "," and depth == 0:
            args.append(cur.strip())
            cur = ""
            continue
        depth += (ch == "(") - (ch == ")")
        cur += ch
    args.append(cur.strip())
    return args


def grid_cells(src):
    for m in re.finditer(r"lv_obj_set_grid_cell\s*\(", src):
        i, depth = m.end(), 1
        while depth:
            depth += (src[i] == "(") - (src[i] == ")")
            i += 1
        args = split_args(src[m.end():i - 1])
        if len(args) == 7:
            line = src.count("\n", 0, m.start()) + 1
            yield line, args[5], args[6]


def main():
    sections = target_sections()
    failures, checked = [], {}
    for path in sorted((ROOT / "src/ui").glob("*.c")):
        src = path.read_text(errors="replace")
        m = re.search(r"static\s+lv_coord_t\s+row_dsc\[\]\s*=\s*\{\s*(UI_\w+_ROWS)\s*\}", src)
        if not m:
            continue
        macro = m.group(1)
        names = {}
        names.update(defines(UI_H))
        names.update(defines(src))
        names.update(enum_values(src))
        for target, section in sections.items():
            tracks = track_count(section, macro)
            if tracks is None:
                continue
            for line, row_expr, span_expr in grid_cells(src):
                row, span = evaluate(row_expr, names), evaluate(span_expr, names)
                if row is None or span is None:
                    continue  # runtime value (loop variable, parameter)
                checked[path.name] = checked.get(path.name, 0) + 1
                if row < 0 or span < 1 or row + span > tracks:
                    failures.append("%s:%d [%s] row %s=%d span %s=%d > %s=%d tracks" % (
                        path.relative_to(ROOT), line, target, row_expr, row, span_expr, span,
                        macro, tracks))

    # The pages that overflowed in V0.6 must actually be covered by this test.
    for required in ("page_record.c", "page_wifi.c", "page_analog_rssi.c"):
        if not checked.get(required):
            failures.append("%s: no grid cell was evaluated (test lost coverage)" % required)

    for f in failures:
        print("FAIL", f)
    print("grid cells checked:", sum(checked.values()), "in", len(checked), "pages")
    if failures:
        return 1
    print("PASS test_grid_bounds")
    return 0


if __name__ == "__main__":
    sys.exit(main())
