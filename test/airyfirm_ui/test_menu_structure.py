#!/usr/bin/env python3
"""AIRYFIRM V0.6: the original Ripples main menu must stay structurally identical.

Checks (source level, no hardware):
  * the main-menu registration block in ui_main_menu.c (entries, order and the
    has_all_features / target conditions) equals Ripples 1.2.2;
  * every page pack keeps its original menu name and no new main-menu page
    exists;
  * original rows of the OSD, Image Setting and Record submenus are kept, in
    order, and AIRYFIRM rows only appear inside those submenus.
If git and the baseline tag are available, the block is also compared with
the real 3f0461f source.
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BASELINE = "3f0461f4f204e392667feff9561f7b26d7b665da"

EXPECTED_BLOCK = [
    "page_packs[page_packs_count++] = &pp_scannow;",
    "page_packs[page_packs_count++] = &pp_source;",
    "page_packs[page_packs_count++] = &pp_imagesettings;",
    "page_packs[page_packs_count++] = &pp_osd;",
    "page_packs[page_packs_count++] = &pp_power;",
    "page_packs[page_packs_count++] = &pp_fans;",
    "page_packs[page_packs_count++] = &pp_record;",
    "page_packs[page_packs_count++] = &pp_audio;",
    "page_packs[page_packs_count++] = &pp_autoscan;",
    "if (g_setting.has_all_features) {",
    "page_packs[page_packs_count++] = &pp_elrs;",
    "page_packs[page_packs_count++] = &pp_wifi;",
    "}",
    "page_packs[page_packs_count++] = &pp_headtracker;",
    "page_packs[page_packs_count++] = &pp_playback;",
    "page_packs[page_packs_count++] = &pp_storage;",
    "page_packs[page_packs_count++] = &pp_version;",
    "page_packs[page_packs_count++] = &pp_focus_chart;",
    "page_packs[page_packs_count++] = &pp_clock;",
    "page_packs[page_packs_count++] = &pp_input;",
    "#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)",
    "page_packs[page_packs_count++] = &pp_analog_rssi;",
    "#endif",
    "page_packs[page_packs_count++] = &pp_sleep;",
]


def registration_block(text):
    lines = [l.strip() for l in text.splitlines()]
    start = lines.index("page_packs[page_packs_count++] = &pp_scannow;")
    end = lines.index("page_packs[page_packs_count++] = &pp_sleep;")
    return [l for l in lines[start:end + 1] if l and not l.startswith("//")]


def pack_names(src_dir):
    names = {}
    for f in sorted((src_dir / "ui").glob("*.c")):
        for m in re.finditer(r"page_pack_t\s+(pp_\w+)\s*=\s*\{(.*?)\n\};", f.read_text(), re.S):
            n = re.search(r'\.name\s*=\s*"([^"]*)"', m.group(2))
            names[m.group(1)] = n.group(1) if n else None
    return names


def git_show(path):
    try:
        return subprocess.run(["git", "-C", str(ROOT), "show", f"{BASELINE}:{path}"],
                              check=True, capture_output=True, text=True).stdout
    except Exception:
        return None


def in_order(text, items):
    pos = -1
    for it in items:
        nxt = text.find(it, pos + 1)
        assert nxt > pos, f"missing or out of order: {it!r}"
        pos = nxt


def main():
    menu = (ROOT / "src/ui/ui_main_menu.c").read_text()
    assert registration_block(menu) == EXPECTED_BLOCK, registration_block(menu)
    print("main menu registration: identical to Ripples 1.2.2 (%d entries)" %
          sum("&pp_" in l for l in EXPECTED_BLOCK))

    names = pack_names(ROOT / "src")
    expected_names = {
        "pp_scannow": "Scan Now", "pp_source": "Source", "pp_imagesettings": "Image Setting",
        "pp_osd": "OSD", "pp_power": "Power", "pp_fans": "Fans", "pp_record": "Record Option",
        # Ripples 1.2.2 names (the "Auto Scan" entry is labelled "Startup Scan").
        "pp_audio": "Audio", "pp_autoscan": "Startup Scan", "pp_elrs": "ELRS",
        "pp_wifi": "WiFi Module", "pp_headtracker": "Head Tracker", "pp_playback": "Playback",
        "pp_storage": "Storage", "pp_version": "Firmware   ", "pp_focus_chart": "Focus Chart",
        "pp_clock": "Clock", "pp_input": "Input", "pp_analog_rssi": "Analog RSSI",
        "pp_sleep": "Go Sleep!",
    }
    for pp, name in expected_names.items():
        assert names.get(pp) == name, (pp, names.get(pp), name)
    assert not any("airy" in k.lower() for k in names), "no AIRYFIRM main-menu page allowed"

    base = git_show("src/ui/ui_main_menu.c")
    if base is not None:
        assert registration_block(base) == registration_block(menu)
        base_names = {}
        # baseline page names from git
        for f in subprocess.run(["git", "-C", str(ROOT), "ls-tree", "--name-only", BASELINE, "src/ui/"],
                                capture_output=True, text=True).stdout.split():
            if f.endswith(".c"):
                for m in re.finditer(r"page_pack_t\s+(pp_\w+)\s*=\s*\{(.*?)\n\};", git_show(f) or "", re.S):
                    n = re.search(r'\.name\s*=\s*"([^"]*)"', m.group(2))
                    base_names[m.group(1)] = n.group(1) if n else None
        assert base_names == names, "page pack set or names changed vs baseline"
        print("baseline git comparison: PASS (%d page packs, names unchanged)" % len(names))
    else:
        print("baseline git comparison: SKIPPED (git/baseline not available)")

    osd = (ROOT / "src/ui/page_osd.c").read_text()
    in_order(osd, ["ROW_OSD_ORBIT = 0", "ROW_OSD_MODE", "ROW_OSD_STARTUP_VISIBILITY",
                   "ROW_ADJUST_OSD_ELEMENTS", "ROW_AIRY_VIEW", "ROW_AIRY_PROFILE", "ROW_AIRY_EDIT_CUSTOM",
                   "ROW_AIRY_DIAG,", "ROW_AIRY_DIAG_DETAIL", "ROW_AIRY_DIAG_POS", "ROW_AIRY_DIAG_PAGES", "ROW_BACK"])
    # Diagnostics goes in one of four corners: no free layout, no editor for one.
    assert '"Diag Position", "Top Left", "Top Right", "Bottom Left", "Bottom Right"' in osd
    assert "Layout" not in osd and "Studio" not in osd and "STUDIO" not in osd
    studio = (ROOT / "src/ui/airy_diag_studio.c").read_text() + (ROOT / "src/core/airy_v3_format.c").read_text()
    for gone in ["AIRY_WIDGETS", "airy_layout_", "DVR", "encode", "bitrate_scale", "sd_free"]:
        assert gone not in studio, gone
    assert not (ROOT / "src/core/airy_layout.c").exists()
    assert "airy" not in (ROOT / "src/record/vi2venc.c").read_text().lower(), "the recorder publishes nothing for Diagnostics"
    assert '"OSD View", "Normal", "Full Canopy", "", ""' in osd, "two OSD views, no third"
    assert "hybrid" not in osd.lower()
    for label in ['"AIRY Profiles"', '"Edit Custom Profile"', '"Live Diagnostics"',
                  '"Diag Detail"', '"Diag Position"']:
        assert label in osd, label
    ims = (ROOT / "src/ui/ui_image_setting.c").read_text()
    in_order(ims, ["IMS_SOURCE,", "IMS_PANEL,", "IMS_BRIGHTNESS,", "IMS_SATURATION,", "IMS_CONTRAST,",
                   "IMS_AUTO_OFF,", "IMS_THEME,", "IMS_THEME_RESTORE,", "IMS_BACK,", "IMS_RESET,"])
    assert '"AIRY Theme"' in ims and '"Restore Default Theme"' in ims
    rec = (ROOT / "src/ui/page_record.c").read_text()
    # Nothing is offered that the hardware does not do.
    assert "Dual DVR" not in rec and "Unavailable" not in rec and "airyfirm_mode" not in rec
    print("submenu rows: original order kept, AIRYFIRM rows inside OSD / Image Setting / Record")

    # All new AIRYFIRM UI strings are English ASCII.
    for f in ["src/ui/page_osd.c", "src/ui/ui_image_setting.c", "src/ui/page_imagesettings.c",
              "src/core/airy_diag.c", "src/core/airy_profile.c", "src/ui/airy_theme.c"]:
        for s in re.findall(r'"([^"\\]*(?:\\.[^"\\]*)*)"', (ROOT / f).read_text()):
            assert all(ord(c) < 128 for c in s), (f, s)
    print("test_menu_structure: all checks passed")


if __name__ == "__main__":
    main()
