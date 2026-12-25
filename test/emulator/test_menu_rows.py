#!/usr/bin/env python3
"""Every menu row the dial can select is really on screen (BoxPro emulator).

  test_menu_rows.py BUILD_DIR OUT_DIR [--osd-mode 4x3|16x9] [--pages FIRST:LAST] [--shots]

Found on the real goggle: the OSD page's last row was below the screen. Counting
the selected index, as an earlier test did, cannot see that. Here the emulator
reports for each dial step (audit_row in ui_main_menu.c) the part of the row left
after clipping by every parent, and this test requires all of it, for every row
of every page, in both directions. On the OSD page it also requires clear space
below the row, readable text inside a 4:3 picture, and that the ON/OFF arrows
agree with setting.ini after a press, after another, and when the page is
opened again. Needs Xvfb, xdotool and (for --shots) ImageMagick."""
import argparse, os, re, shutil, subprocess, sys, time

ap = argparse.ArgumentParser()
ap.add_argument("build"); ap.add_argument("out"); ap.add_argument("--osd-mode", default="16x9", choices=["4x3", "16x9"])
ap.add_argument("--pages", default="0:19"); ap.add_argument("--shots", action="store_true")
a = ap.parse_args()
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.abspath(a.out); shutil.rmtree(OUT, ignore_errors=True); os.makedirs(OUT + "/sd/movies"); os.makedirs(OUT + "/sd/DCIM/100HDZRO")
LOG, INI = OUT + "/log", OUT + "/setting.ini"; DISP = ":%d" % (600 + os.getpid() % 300)
OSD, BOTTOM, CLEAR = 3, 719, 20    # the panel has 720 lines; LVGL draws 728 (DISP_OVERSCAN)
env = dict(os.environ, DISPLAY=DISP, HDZ_APP_ROOT=ROOT + "/mkapp/app", HDZ_EXTSD_ROOT=OUT + "/sd", HDZ_MEDIA_DIR=OUT + "/sd/DCIM/100HDZRO",
           ASAN_OPTIONS="halt_on_error=0:detect_leaks=0:log_path=%s/asan" % OUT, UBSAN_OPTIONS="log_path=%s/ubsan:print_stacktrace=1" % OUT)
with open(INI, "w") as f:
    f.write("[autoscan]\nstatus=2\n[osd]\nembedded_mode=%d\n[airy]\nprofile=3\nosd_view=1\ncanopy_boot=1\n" % (a.osd_mode == "16x9"))
fails = []
def check(ok, what):
    if not ok: fails.append(what); print("FAIL", what, flush=True)
def log(): return open(LOG, errors="ignore").read()
def rows(t):
    R = r"MENU page='(.*?)' row=(\d+)/(\d+) box=(-?\d+)\.\.(-?\d+) seen=(-?\d+)\.\.(-?\d+) hidden=(\d) fits=(\d) right=(\d+) sel='(.*?)' text='(.*?)'"
    return [dict(zip("page row max y1 y2 s1 s2 hidden fits right sel text".split(), [int(x) if re.fullmatch(r"-?\d+", x) else x for x in m])) for m in re.findall(R, t)]
def key(k, hold=.06):
    for act in ("keydown", "keyup"):
        subprocess.run(["xdotool", act, k], env=env, check=True)
        time.sleep(hold if act == "keydown" else .1)
def step(k, hold=.06):
    """Press and wait for the page's own report of the result."""
    n = len(rows(log())); key(k, hold); t = time.time()
    while time.time() - t < 8:
        r = rows(log())
        if len(r) > n: return r[-1]
        time.sleep(.05)
    return None
def shot(name):
    if a.shots: time.sleep(.5); subprocess.run("import -window root png:- | convert - -crop 1280x720+320+180 +repage '%s/%s.png'" % (OUT, name), shell=True, env=env)
def ini(k):
    m = re.search(r"^%s\s*=\s*(\d+)" % k, open(INI).read(), re.M); return int(m.group(1)) if m else None

xv = subprocess.Popen(["Xvfb", DISP, "-screen", "0", "1920x1080x24"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(1.5)
app = subprocess.Popen([os.path.abspath(a.build) + "/HDZGOGGLE"], cwd=OUT, env=env, stdin=subprocess.DEVNULL, stdout=open(LOG, "w"), stderr=subprocess.STDOUT)
try:
    t = time.time()
    while "AIRY loop" not in log() and time.time() - t < 90 and app.poll() is None: time.sleep(.5)
    first, last = map(int, a.pages.split(":")); pos = 0
    for page in range(first, last + 1):
        while pos < page: key("s"); time.sleep(.25); pos += 1
        r = step("d")
        if page == 0: time.sleep(14)                    # Scan Now scans on entry
        if r is None or r["page"] == "Image Setting":       # no rows, or its own full-screen editor
            key("d", .9); time.sleep(2.5); key("d", .9) if r else None; time.sleep(1); continue
        name, n = r["page"], r["max"]; got = {}
        for k in "sw":
            for i in range(n + 1):
                r = step(k)
                check(r is not None and r["page"] == name, "%s: no answer to the dial" % name)
                if r is None: break
                got[r["row"]] = r; w = "%s row %d '%s'" % (name, r["row"], r["text"])
                check(not r["hidden"] and (r["y1"], r["y2"]) == (r["s1"], r["s2"]) and r["y2"] <= BOTTOM, w + ": not fully on screen, row %d..%d, seen %d..%d" % (r["y1"], r["y2"], r["s1"], r["s2"]))
                if page == OSD:
                    check(r["y2"] <= BOTTOM - CLEAR, w + ": only %d px above the bottom edge" % (BOTTOM - r["y2"]))
                    check(r["fits"], w + ": text wider than its label, it scrolls sideways"); check(r["right"] <= 1120, w + ": right edge %d outside 4:3" % r["right"])
                    if k == "s": shot("osd-row%02d" % r["row"])
        print("%-14s %2d of %2d rows selected, all checked" % (name, len(got), n), flush=True)
        if page == OSD:
            check(len(got) == n, "OSD: %d of %d rows reached" % (len(got), n)); check("Back" in got[n - 1]["text"], "OSD: the last row is not Back")
            r = step("s")
            while r["text"] != "Diag Position": r = step("s")
            seen = []
            for _ in range(4):
                corner = ["Top Left", "Top Right", "Bottom Left", "Bottom Right"][ini("diag_pos")] if seen else None
                check(corner in (None, r["sel"]), "Diag Position shows '%s', setting.ini says '%s'" % (r["sel"], corner)); seen.append(r["sel"]); shot("corner-" + r["sel"].replace(" ", "")); r = step("d")
            check(sorted(seen) == ["Bottom Left", "Bottom Right", "Top Left", "Top Right"] and r["sel"] == seen[0], "Diag Position: four corners, no fifth: %s" % seen)
            print("Diag Position  %s" % ", ".join(seen), flush=True)
            for text, k in (("OSD View", "osd_view"), ("Canopy Boot", "canopy_boot")):
                on, off = ("Full Canopy", "Normal") if k == "osd_view" else ("ON", "OFF"); r = step("s")
                while r["text"] != text: r = step("s")
                for press in range(3):
                    want = {1: on, 0: off}[ini(k)]
                    check(r["sel"] == want, "%s shows '%s', setting.ini says %s" % (text, r["sel"], want)); shot("%s-%s" % (k, r["sel"].replace(" ", "")))
                    if press < 2: r = step("d")
                r = step("d"); left = r["sel"]          # leave it the other way round
                key("d", .9); time.sleep(1); r = step("d")
                while r["text"] != text: r = step("s")
                check(r["sel"] == left == {1: on, 0: off}[ini(k)], "%s: after reopening '%s', left at '%s'" % (text, r["sel"], left))
                print("%-14s arrow and setting.ini agree, also after reopening" % text, flush=True)
        mark = len(log()); key("d", .9); time.sleep(1)
    check(app.poll() is None, "the emulator crashed, exit=%s" % app.poll())
finally:
    if app.poll() is None: app.terminate()
    try: app.wait(20)
    except subprocess.TimeoutExpired: app.kill()
    xv.terminate()
san = [f for f in os.listdir(OUT) if re.match(r"(asan|ubsan)\.", f)]; check(not san, "sanitizer reports %s" % san)
print("test_menu_rows OSD Mode %s pages %s: %s" % (a.osd_mode, a.pages, "PASS" if not fails else "FAIL (%d)" % len(fails)))
sys.exit(bool(fails))
