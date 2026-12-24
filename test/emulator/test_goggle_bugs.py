#!/usr/bin/env python3
"""The faults found on the first real BoxPro, each from power-on, by the goggle's
own buttons, judged on the picture (BoxPro emulator).

  test_goggle_bugs.py BUILD_DIR OUT_DIR PART        PART:
    boot:N     N power-ons straight into HDZero, the signal at a random moment: the
               boot screen is really seen each time, and leaves once there is a signal
    channel    the dial changes the channel: under the boot screen, in the Canopy (Full, Hybrid)
    craft      Betaflight's craft name in Full and Hybrid; warnings stay
    persist    a setting changed and the battery pulled at once: it holds
    diag       "Live Diagnostics: On" is Diagnostics V3, with settings files of older versions too
A pass here is NOT a pass on the goggle: the FPGA, the panel and the receiver are
not emulated. Needs Xvfb, xdotool, ImageMagick, python3-pil and numpy."""
import os, random, re, shutil, subprocess, sys, time
import numpy as np
from PIL import Image
BUILD, OUT, PART = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), sys.argv[3]
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
shutil.rmtree(OUT, ignore_errors=True); os.makedirs(OUT); fails = []
DISP = ":%d" % (1000 + os.getpid() % 5000)
xv = subprocess.Popen(["Xvfb", DISP, "-screen", "0", "1920x1080x24"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(1.2)
def check(ok, what, extra=""):
    print("%-70s %s %s" % (what, "PASS" if ok else "FAIL", extra), flush=True)
    if not ok: fails.append(what)
class Goggle:
    """One power-on. ini: extra lines per section; direct: start in HDZero, not in the menu."""
    def __init__(s, name, airy="", direct=False, keep=False, env={}):
        s.d = OUT + "/" + name; s.ini = s.d + "/setting.ini"; s.ctlf = s.d + "/ctl"
        if not keep:
            os.makedirs(s.d + "/sd/movies"); os.makedirs(s.d + "/sd/DCIM/100HDZRO")
            open(s.ini, "w").write("[autoscan]\nstatus=%d\nsource=1\n[scan]\nchannel=1\n[osd]\nembedded_mode=1\n[record]\nmode_manual=true\n[airy]\n%s" % (1 if direct else 2, airy))
        s.log = s.d + "/log"; s.env = dict(os.environ, DISPLAY=DISP, HDZ_APP_ROOT=ROOT + "/mkapp/app", HDZ_EXTSD_ROOT=s.d + "/sd", HDZ_MEDIA_DIR=s.d + "/sd/DCIM/100HDZRO",
            AIRY_CANOPY_EMU_CONTROL=s.ctlf, AIRY_CANOPY_EMU_FC_DYNAMIC="1", ASAN_OPTIONS="halt_on_error=0:detect_leaks=0:log_path=%s/asan" % s.d, UBSAN_OPTIONS="log_path=%s/ubsan" % s.d, **env)
        if not os.path.exists(s.ctlf): s.ctl("")
        s.app = subprocess.Popen([BUILD + "/HDZGOGGLE"], cwd=s.d, env=s.env, stdin=subprocess.DEVNULL, stdout=open(s.log, "w"), stderr=subprocess.STDOUT)
    def ctl(s, t): open(s.ctlf + ".n", "w").write(t + "\n"); os.rename(s.ctlf + ".n", s.ctlf)
    def text(s): return open(s.log, errors="ignore").read()
    def ready(s): return s.until(lambda: "AIRY loop" in s.text(), 90)
    def until(s, f, limit=12):
        t = time.time()
        while time.time() - t < limit:
            try:
                if f(): return True
            except Exception: pass
            time.sleep(.25)
        return False
    def key(s, k, hold=.07, after=.35):
        for a in ("keydown", "keyup"):
            subprocess.run(["xdotool", a, k], env=s.env); time.sleep(hold if a == "keydown" else after)
    def pic(s, name=None):
        p = subprocess.run(["import", "-window", "root", "-depth", "8", "ppm:-"], env=s.env, capture_output=True).stdout
        import io; im = Image.open(io.BytesIO(p)).convert("RGB").crop((320, 180, 1600, 900))
        if name: im.save("%s/%s.png" % (s.d, name))
        return np.asarray(im).astype(int)
    def grid(s): return [m for m in re.findall(r"^\d\d\|(.*)\|$", open(s.ctlf + ".out").read(), re.M)]
    def menu_row(s, page, want):
        """Main menu -> page -> the row whose text starts so, by dial and Enter."""
        rows = lambda: re.findall(r"MENU page='.*?' row=(\d+)/\d+ .*? sel='(.*?)' text='(.*?)'", s.text())
        def step(k, after=.1):          # one press, then the page's own answer
            n = len(rows()); s.key(k, after=after); s.until(lambda: len(rows()) > n, 8); return rows()[-1]
        for _ in range(page): s.key("s", after=.3)
        r = step("d", .5)
        for _ in range(20):
            if r[2].startswith(want): return r[1]
            r = step("s")
        return None
    def ini_get(s, sec, k):
        m = re.search(r"\[%s\](.*?)(\n\[|$)" % sec, open(s.ini).read(), re.S); m = m and re.search(r"^%s\s*=\s*(.*?)\s*$" % k, m.group(1), re.M); return m.group(1) if m else None
    def off(s):
        alive = s.app.poll() is None
        if alive: s.app.terminate()
        try: s.app.wait(20)
        except subprocess.TimeoutExpired: s.app.kill()
        san = [f for f in os.listdir(s.d) if re.match(r"(asan|ubsan)\.", f)]
        if not alive or san: check(False, "%s: alive and clean" % os.path.basename(s.d), "exit=%s %s" % (s.app.returncode, san))
CANOPY = "profile=4\ncanopy_hud=1\ncanopy_43=1\n"
veil = lambda p: bool((abs(p[60:140, 300:900] - [8, 9, 12]).max(axis=2) <= 3).mean() > .95)   # the boot screen's ground
tag = lambda p: int(((p[0:40, 560:800] - [127] * 3).__abs__().max(axis=2) > 60).sum())            # ink where the channel tag is
wing = lambda p: bool((p[540:700, 175:300].max(axis=2) < 60).mean() > .4)                          # the left wing's ground, 4:3
try:
    if PART.startswith("boot"):
        seen = []; late = []
        for i in range(int(PART.split(":")[1])):
            ms = random.choice([0, 0, 300, 900, 2500, 5000]); g = Goggle("b%d" % i, CANOPY + "canopy_hybrid=0\ncanopy_boot=1\n", direct=i % 3 != 2, env={"AIRY_CANOPY_TEST_SIGNAL_MS": str(ms)})
            if i % 3 == 2: g.ready(); time.sleep(1); g.key("d", .9)       # power-on into the menu, then into the picture
            t0 = time.time(); first = last = None
            while time.time() - t0 < 60:
                v = veil(g.pic()); now = time.time()
                if v: first = first or now; last = now
                elif first and now - last > 1: break
            seen.append(round(last - first, 1) if first else 0); p = g.pic("after")
            told = re.findall(r"over after (\d+) ms on a lit panel", g.text())      # the pictures alone are too far apart under load
            seen[-1] = (seen[-1], told and int(told[0]))
            if not (first and told and int(told[0]) >= 1500 and not veil(p)): late.append((i, ms, seen[-1]))
            g.off()
        check(not late, "boot screen in the picture, >= 1.5 s on a lit panel, gone after the signal", "seconds seen %s bad %s" % (seen, late))
        g = Goggle("boot-off", CANOPY + "canopy_boot=0\n", direct=True); t0 = time.time(); any_ = False
        while time.time() - t0 < 25: any_ |= veil(g.pic())
        check(not any_, "Canopy Boot OFF: never shown"); g.off()
    elif PART == "channel":
        g = Goggle("veil", CANOPY + "canopy_hybrid=0\ncanopy_boot=1\n", direct=True, env={"AIRY_CANOPY_TEST_NO_SIGNAL": "1"}); g.ready()
        check(g.until(lambda: veil(g.pic()), 30), "no signal: the boot screen is up"); time.sleep(3)
        g.key("s"); p = g.pic("dial"); check(not veil(p) and tag(p) > 300, "first dial step: boot screen gone, channel tag on screen", "ink %d" % tag(p))
        g.key("s"); g.key("d", after=1.2); p = g.pic("confirmed")
        check(g.ini_get("scan", "channel") == "3", "Enter stores the channel", "R%s" % g.ini_get("scan", "channel")); check(tag(p) > 200, "and it is confirmed on screen", "ink %d" % tag(p))
        g.key("d", .9, 3); check(not veil(g.pic("menu")) and "btn_press" in g.text(), "long Enter still opens the menu"); g.off()
        for hyb in (0, 1):
            m = "Hybrid" if hyb else "Full"; g = Goggle("c%d" % hyb, CANOPY + "canopy_hybrid=%d\ncanopy_boot=0\n" % hyb, direct=True); g.ready(); time.sleep(4)
            q = tag(g.pic("rest")); g.key("w"); p = g.pic("dial"); check(tag(p) > q + 300, "Canopy %s: the dial shows the channel" % m, "ink %d -> %d" % (q, tag(p)))
            g.key("w"); g.key("d", after=1.2); p = g.pic("confirmed"); check(g.ini_get("scan", "channel") not in ("1", None) and tag(p) > q + 200, "Canopy %s: Enter tunes and confirms" % m, "ch %s ink %d" % (g.ini_get("scan", "channel"), tag(p)))
            check(g.until(lambda: tag(g.pic()) <= q + 60, 15), "Canopy %s: the tag leaves again" % m); g.off()
    elif PART == "craft":
        for hyb in (0, 1):
            m = "Hybrid" if hyb else "Full"; g = Goggle("k%d" % hyb, CANOPY + "canopy_hybrid=%d\ncanopy_boot=0\n" % hyb, direct=True); has = lambda t: any(t in r for r in g.grid())
            base = "source=0\ngrounded\n"; g.ctl(base + "craft=CRAFT_NAME"); g.ready()
            if hyb: check(g.until(lambda: has("CRAFT_NAME") and has("1250")), "Hybrid: Betaflight's OSD is complete, name included"); g.off(); continue
            check(g.until(lambda: not has("1250")) and g.until(lambda: not has("CRAFT_NAME")), "Full: the unset name CRAFT_NAME is not shown"); g.pic("unset")
            g.ctl(base + "craft=MY QUAD"); time.sleep(6); check(has("MY QUAD"), "Full: an unproven text stays (it could be a warning)"); g.off()
            g = Goggle("name", CANOPY + "canopy_hybrid=0\ncanopy_boot=0\n", direct=True); g.ctl(base + "craft=MY QUAD"); g.ready(); time.sleep(16)
            g.ctl("source=0\ncraft=MY QUAD"); check(g.until(lambda: not has("MY QUAD") and not has("1250"), 25), "Full: after arming once the name is gone"); g.pic("named")
            for w in ("FAIL SAFE", "THROTTLE", "SOMETHING NEW", "LOW BATTERY"):
                g.ctl("source=0\ncraft=MY QUAD\nwarn=" + w); check(g.until(lambda: has(w) and not has("MY QUAD")), "Full: warning '%s' shown, name not" % w)
            g.ctl("source=0\ncraft=MY QUAD\nmenu"); check(g.until(lambda: has("-- MAIN --") and has("SAVE/EXIT")), "Full: Betaflight's menu is complete"); g.off()
            g = Goggle("name", keep=True); g.ctl(base + "craft=MY QUAD"); g.ready(); g.key("d", .9, 3); check(g.until(lambda: not has("1250") and not has("MY QUAD"), 15), "Full: known from the first frame after a restart"); g.off()
    elif PART == "persist":
        g = Goggle("p", CANOPY + "canopy_boot=1\n"); g.ready(); keep = {}
        for want in ("Canopy HUD", "Canopy Boot", "Canopy Mode", "Canopy Ratio"):
            g.menu_row(0 if keep else 3, want); g.key("d", after=.5); keep[want] = re.findall(r"sel='(.*?)' text='%s'" % want, g.text())[-1]; g.key("d", .9, 1)
        g.app.kill(); g.app.wait()          # the battery is pulled
        g = Goggle("p", keep=True); g.ready(); now = {}
        for want in keep: now[want] = g.menu_row(0 if now else 3, want); g.key("d", .9, 1)
        check(now == keep and keep["Canopy Boot"] == "OFF", "settings hold after the battery is pulled", str(now)); g.off()
    elif PART == "diag":
        for name, airy in (("fresh", ""), ("old-off", "profile=0\ndiag=0\ndiag_v3=0\n"), ("old-v2", "profile=3\ndiag=1\ndiag_level=0\ndiag_pos=1\n"), ("v3-saved", "profile=0\ndiag=1\ndiag_v3=1\n"), ("canopy", CANOPY + "canopy_hybrid=0\ncanopy_boot=0\n")):
            g = Goggle(name, airy); g.ready(); sel = g.menu_row(3, "Live Diagnostics")
            if sel != "On": g.key("d", after=.6)
            sel = re.findall(r"sel='(.*?)' text='Live Diagnostics'", g.text())[-1]; g.key("d", .9, 1.5); g.key("d", .9, 4)
            ok = False
            for _ in range(6):          # it may just be moving clear of Betaflight's text: picture first, then where it is
                p = g.pic("live"); pan = re.findall(r"AIRY V3 panel key=(\d+) x=(\d+) y=(\d+) w=(\d+) h=(\d+) title='(.*?)'", g.text())
                if pan:
                    x, y, w, h = map(int, pan[-1][1:5]); box = p[y:y + h, x:x + w]; ok = (abs(box - 30).max(axis=2) <= 2).mean() > .5 and (box.min(axis=2) > 200).mean() > .01
                if ok: break
                time.sleep(.7)
            check(sel == "On" and ok and pan[-1][5].startswith("V3 | "), "%s: Live Diagnostics On draws the V3 panel" % name, str(pan[-1:]))
            if name != "v3-saved":      # there the pilot's own V3 widgets are up too, on the same half black
                check(int((abs(p[50:520] - 63).max(axis=2) <= 2).sum()) < 400, "%s: no V2 label (white on half black) on screen" % name)
            if name == "canopy": check(wing(p), "canopy: the wings stay beside it")
            g.key("s", after=.4); check(tag(g.pic()) > 300, "%s: the dial is still the channel's" % name)
            if name == "fresh":
                g.key("d", after=3); g.key("d", .9, 3); r = g.menu_row(0, "Diagnostics V3"); titles = set()
                g.key("d", after=4)
                for i in range(7): titles |= set(re.findall(r"title='(\w+)  \d/7 \| DETAIL 1'", g.text())); g.pic("tab%d" % i); g.key("s", after=.7)
                check(len(titles) == 7, "all seven pages by the dial", " ".join(sorted(titles)))
            g.off()
finally: xv.terminate()
print("test_goggle_bugs %s: %s" % (PART, "PASS" if not fails else "FAIL (%d)" % len(fails))); sys.exit(bool(fails))
