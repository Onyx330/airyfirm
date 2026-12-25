#!/usr/bin/env python3
"""The faults found on the first real BoxPro, each from power-on, by the goggle's
own buttons, judged on the picture (BoxPro emulator).

  test_goggle_bugs.py BUILD_DIR OUT_DIR PART        PART:
    boot:N     N power-ons straight into HDZero, the signal at a random moment: the
               boot screen is really seen each time, and leaves once there is a signal
    channel    the dial changes the channel: under the boot screen, in the Canopy, in Normal
    craft      Betaflight's craft name in the Canopy and in Normal; warnings stay
    persist    a setting changed and the battery pulled at once: it holds
    diag       "Live Diagnostics: On" is Diagnostics V3, with settings files of older versions too
    clock      the Clock page: year and month changed, lists left open, the clock set (with
               ASan: the open list kept the text that a new list of days had freed)
    diag-pos:43|169   Diagnostics in each of the four corners, three details, all seven pages: inside
               the picture, clear of the wings and of Betaflight's OSD
    whoop      the wings of a 1S whoop without GPS, of a GPS quad, and with nothing to read
    view-menu:N       N times Normal -> Canopy -> Normal by the menu row, each of the four profiles
    view-channel      Canopy -> another channel -> Normal
    view-signal       Canopy -> the signal is lost -> Normal; also back in the Canopy
    view-button       the OSD switched off in the Canopy by the button -> Normal
    view-mode         Canopy -> camera modes, sources, REC -> Normal
    view-old          settings files of older versions (Hybrid, HUD off, Full), and a restart
    view-motion       the wings' way in and out: time, cost, Betaflight's warning always there
The view parts look at the goggle's own indicators on the picture: before, and after the Canopy.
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
CANOPY = "profile=3\nosd_view=1\ncanopy_43=1\n"; NORMAL = CANOPY.replace("osd_view=1", "osd_view=0")
veil = lambda p: bool((abs(p[60:140, 300:900] - [8, 9, 12]).max(axis=2) <= 3).mean() > .95)   # the boot screen's ground
tag = lambda p: int(((p[0:40, 560:800] - [127] * 3).__abs__().max(axis=2) > 60).sum())            # ink where the channel tag is
wing = lambda p: bool((p[540:700, 175:300].max(axis=2) < 60).mean() > .4)                          # the left wing's ground, 4:3
def ink(p, x0, x1): return (abs(p[0:42, x0:x1] - 127).max(axis=2) > 40)
def native(p): return np.concatenate([ink(p, 0, 170), ink(p, 1010, 1280)], axis=1)       # fan, lock, VTX temp ... SD, VLQ, antennas; not the clock
def same(a, b):         # the goggle's Orbit (against burn-in) moves the whole OSD by a few pixels
    return any(int((np.roll(a, (y, x), (0, 1)) ^ b)[5:-5].sum()) <= max(30, .08 * b.sum()) for y in range(-4, 5) for x in range(-4, 5))
full_tele = lambda g: any("1250" in r for r in g.grid()) and any("R:1:25" in r for r in g.grid())
canopy_on = lambda g: wing(g.pic()) and not any("1250" in r for r in g.grid())
class View:
    """A goggle in the picture; remembers what its Normal OSD looks like."""
    def __init__(s, name, airy=None, ref=None, **k):
        s.g = Goggle(name, (NORMAL + "canopy_boot=0\n") if airy is None else airy, direct=True, **k); s.first = 3; s.g.ctl("source=0"); s.g.ready(); time.sleep(5)
        s.ref = ref; old = None
        for _ in range(12 if ref is None else 0):       # the antenna bars need a few answers of the receiver
            s.ref = native(s.g.pic("0-normal"))
            if old is not None and same(old, s.ref): break
            old = s.ref; time.sleep(2.5)
    def view(s, want):          # by the menu row, however it stands
        s.g.key("d", .9, 1); s.g.until(lambda: not s.picture(), 6); time.sleep(1); r = s.g.menu_row(s.first, "OSD View"); s.first = 0
        if r != want: s.g.key("d", after=.5)
        s.g.key("d", .9, .8)                # out of the page, then out of the menu: on a busy machine a press can be late
        for _ in range(3):
            s.g.key("d", .9, .6)
            if s.g.until(s.picture, 6): return
        check(False, "back in the picture")
    def picture(s): p = s.g.pic(); return bool((abs(p[60:680, 460:470] - 127).max(axis=2) <= 2).mean() > .7)      # the key grey, not the menu
    def normal(s, what):        # everything of the goggle's and of Betaflight's is there, no wing
        ok = s.g.until(lambda: same(native(s.g.pic()), s.ref) and full_tele(s.g) and not wing(s.g.pic()), 12)
        p = s.g.pic(re.sub(r"\W+", "-", what)); check(ok, what, "" if ok else "goggle ink %d of %d, Betaflight %s, wing %s" % (native(p).sum(), s.ref.sum(), full_tele(s.g), wing(p))); return ok
try:
    if PART.startswith("view-menu"):
        for prof, pn in ((3, "Custom"), (0, "Freestyle"), (1, "Race"), (2, "Clean")):
            v = View("m%d" % prof, NORMAL.replace("profile=3", "profile=%d" % prof) + "canopy_boot=0\n"); good = 0; N = int(PART.split(":")[1]) if prof == 3 else 2
            if prof == 3: check(v.ref.sum() > 800, "Custom: the goggle's own indicators are there to begin with", "ink %d" % v.ref.sum())
            for i in range(N):
                v.g.ctl("source=0\nratio43=%d" % (i % 2 == 0)); v.view("Full Canopy")
                ok = v.g.until(lambda: any("1250" in r for r in v.g.grid()) is False and native(v.g.pic()).sum() < 60, 10); v.g.pic("canopy"); v.view("Normal")
                good += ok and v.normal("%s: Normal is whole again (%d)" % (pn, i + 1))
            check(good == N, "%s: %d times into the Canopy and out" % (pn, N)); check(v.g.ini_get("airy", "profile") == str(prof), "%s: still the profile" % pn); v.g.off()
    elif PART == "view-channel":
        v = View("ch")
        for i in range(3):
            v.view("Full Canopy"); check(v.g.until(lambda: canopy_on(v.g), 10), "Canopy on"); v.g.key("s"); v.g.key("d", after=3)
            check(v.g.ini_get("scan", "channel") == str(i + 2), "channel changed in the Canopy"); v.view("Normal"); v.normal("after a channel change (%d)" % (i + 1))
        v.g.off()
    elif PART == "view-signal":
        v = View("sg")
        for i in range(2):
            v.view("Full Canopy"); check(v.g.until(lambda: canopy_on(v.g), 10), "Canopy on"); v.g.ctl("source=0\nnosignal\nsilent\nunlocked"); time.sleep(7); v.g.pic("lost-%d" % i)
            v.view("Normal"); time.sleep(1.5); p = v.g.pic("lost-normal-%d" % i); check(ink(p, 1010, 1280).sum() > .5 * v.ref[:, 170:].sum() and not wing(p), "signal lost: Normal has the goggle's indicators", "ink %d" % ink(p, 1010, 1280).sum())
            v.g.ctl("source=0"); v.normal("after the signal came back (%d)" % (i + 1))
        v.view("Full Canopy"); v.g.ctl("source=0\nnosignal\nsilent\nunlocked"); time.sleep(6); v.g.ctl("source=0"); check(v.g.until(lambda: canopy_on(v.g), 15), "the Canopy is back after a loss"); v.g.off()
    elif PART == "view-button":
        v = View("bt"); v.view("Full Canopy"); check(v.g.until(lambda: canopy_on(v.g), 10), "Canopy on"); v.g.key("d", after=1.5)
        p = v.g.pic("off"); check(not wing(p) and v.g.ini_get("osd", "is_visible") in ("0", "false"), "the button switches the OSD off", str(v.g.ini_get("osd", "is_visible"))); v.view("Normal"); v.normal("Normal chosen while it was off")
        v.g.key("d", after=1.5); check(native(v.g.pic("off-normal")).sum() < 60, "the button still hides the goggle's own"); v.g.key("d", after=1.5); v.normal("and shows it"); v.g.off()
    elif PART == "view-mode":
        v = View("md"); v.view("Full Canopy")
        for what, ctl in (("540p90", "mode=EE"), ("720p60", "mode=99"), ("4:3 picture", "cam43=1"), ("analog", "source=3"), ("HDMI", "source=1")):
            v.g.ctl("source=0\n" + ctl if "source" not in ctl else ctl); time.sleep(4); v.g.ctl("source=0"); check(v.g.until(lambda: canopy_on(v.g), 15), "Canopy after " + what); v.view("Normal"); v.normal("after " + what); v.view("Full Canopy")
        v.g.off()
    elif PART == "view-old":
        ref = None
        for name, airy, can in (("new", "profile=3\nosd_view=0\n", 0), ("hybrid-default", "profile=4\n", 0), ("hybrid", "profile=4\ncanopy_hud=1\ncanopy_hybrid=1\n", 0), ("hud-off", "profile=4\ncanopy_hud=0\ncanopy_hybrid=0\n", 0), ("full", "profile=4\ncanopy_hud=1\ncanopy_hybrid=0\n", 1), ("upstream", "", 0)):
            v = View(name, airy + "canopy_boot=0\n", ref); ref = v.ref if ref is None else ref
            if can: check(v.g.until(lambda: canopy_on(v.g), 10), "old file '%s' opens in the Canopy" % name); v.view("Normal"); v.normal("old file '%s', then Normal" % name)
            else: v.normal("old file '%s' opens in Normal" % name)
            if name == "hybrid":
                v.view("Full Canopy"); check(v.g.until(lambda: canopy_on(v.g), 10), "from there into the Canopy"); time.sleep(.5); v.g.app.kill(); v.g.app.wait()
                v = View(name, "", ref, keep=True); check(v.g.until(lambda: canopy_on(v.g), 10), "battery pulled: starts in the Canopy"); v.view("Normal"); v.normal("after the restart"); check(v.g.ini_get("airy", "canopy_hybrid") == "1", "the old keys are left for older firmware")
            v.g.off()
    elif PART == "view-motion":
        tr = OUT + "/trace"; v = View("mo", env={"AIRY_EMU_TRACE": tr}); g = v.g; lost = seen = 0; gone = []
        g.ctl("source=0\nwarn=FAIL SAFE\nview=0"); check(g.until(lambda: any("FAIL SAFE" in x for x in g.grid())), "the warning is up before it starts")
        frames = lambda: open(tr, errors="ignore").read().count("\nA ")
        for i in range(12):
            for view in (1, 0):
                g.ctl("source=0\nwarn=FAIL SAFE\nview=%d\nratio43=%d" % (view, i % 2)); t = time.time(); n = frames(); end = t + 8      # the mock reads its control file now and then
                while time.time() < end:
                    if frames() > n: end = min(end, time.time() + 1); n = 10 ** 9
                    try: r = g.grid(); full = len(r) > 10
                    except Exception: full = False
                    if full: seen += 1; bad = not any("FAIL SAFE" in x for x in r); lost += bad; bad and gone.append((i, view, round(time.time() - t, 2)))
                    time.sleep(.03)
        check(seen > 200 and lost == 0, "Betaflight's warning is there in every sample, in, out and between", "%d samples, %d without %s" % (seen, lost, gone[:6])); g.ctl("source=0\nview=0"); v.normal("after 12 times in and out"); g.off()
        a = [l.split()[1:] for l in open(tr, errors="ignore") if l.startswith("A ") and len(l.split()) == 5]; cost = sorted(float(x[3]) for x in a); ins = []; last = {}
        for t, w, at, _ in a:       # a way in: from its first frame to the one at 420
            t, at = int(t), float(at); q = last.setdefault(w, [None, 0, 420.])
            if at < q[2] or q[0] is None: q[0], q[1] = t, 0
            q[1] += 1
            if at >= 420 > q[2]: ins.append((t - q[0], q[1]))
            q[2] = at
        dur = sorted(x[0] for x in ins); n = sorted(x[1] for x in ins)
        check(len(ins) == 24 and dur[len(dur) // 2] < 600, "both wings arrive every time", "%d arrivals, median %d ms, %d frames; frame cost here median %.1f ms, worst %.1f ms" % (len(ins), dur[len(dur) // 2], n[len(n) // 2], cost[len(cost) // 2], cost[-1]))
    elif PART.startswith("boot"):
        seen = []; late = []
        for i in range(int(PART.split(":")[1])):
            ms = random.choice([0, 0, 300, 900, 2500, 5000]); g = Goggle("b%d" % i, CANOPY + "canopy_boot=1\n", direct=i % 3 != 2, env={"AIRY_CANOPY_TEST_SIGNAL_MS": str(ms)})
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
        g = Goggle("veil", CANOPY + "canopy_boot=1\n", direct=True, env={"AIRY_CANOPY_TEST_NO_SIGNAL": "1"}); g.ready()
        check(g.until(lambda: veil(g.pic()), 30), "no signal: the boot screen is up"); time.sleep(3)
        g.key("s"); p = g.pic("dial"); check(not veil(p) and tag(p) > 300, "first dial step: boot screen gone, channel tag on screen", "ink %d" % tag(p))
        g.key("s"); g.key("d", after=1.2); p = g.pic("confirmed")
        check(g.ini_get("scan", "channel") == "3", "Enter stores the channel", "R%s" % g.ini_get("scan", "channel")); check(tag(p) > 200, "and it is confirmed on screen", "ink %d" % tag(p))
        g.key("d", .9, 3); check(not veil(g.pic("menu")) and "btn_press" in g.text(), "long Enter still opens the menu"); g.off()
        for nor in (0, 1):
            m = "Normal" if nor else "Full"; g = Goggle("c%d" % nor, (NORMAL if nor else CANOPY) + "canopy_boot=0\n", direct=True); g.ready(); time.sleep(4)
            q = tag(g.pic("rest")); g.key("w"); p = g.pic("dial"); check(tag(p) > q + 300, "%s: the dial shows the channel" % m, "ink %d -> %d" % (q, tag(p)))
            g.key("w"); g.key("d", after=1.2); p = g.pic("confirmed"); check(g.ini_get("scan", "channel") not in ("1", None) and tag(p) > q + 200, "%s: Enter tunes and confirms" % m, "ch %s ink %d" % (g.ini_get("scan", "channel"), tag(p)))
            check(g.until(lambda: tag(g.pic()) <= q + 60, 15), "%s: the tag leaves again" % m); g.off()
    elif PART == "craft":
        for nor in (0, 1):
            m = "Normal" if nor else "Full"; g = Goggle("k%d" % nor, (NORMAL if nor else CANOPY) + "canopy_boot=0\n", direct=True); has = lambda t: any(t in r for r in g.grid())
            base = "source=0\ngrounded\n"; g.ctl(base + "craft=CRAFT_NAME"); g.ready()
            if nor: check(g.until(lambda: has("CRAFT_NAME") and has("1250")), "Normal: Betaflight's OSD is complete, name included"); g.off(); continue
            check(g.until(lambda: not has("1250")) and g.until(lambda: not has("CRAFT_NAME")), "Full: the unset name CRAFT_NAME is not shown"); g.pic("unset")
            g.ctl(base + "craft=MY QUAD"); time.sleep(6); check(has("MY QUAD"), "Full: an unproven text stays (it could be a warning)"); g.off()
            g = Goggle("name", CANOPY + "canopy_boot=0\n", direct=True); g.ctl(base + "craft=MY QUAD"); g.ready(); time.sleep(16)
            g.ctl("source=0\ncraft=MY QUAD"); check(g.until(lambda: not has("MY QUAD") and not has("1250"), 25), "Full: after arming once the name is gone"); g.pic("named")
            for w in ("FAIL SAFE", "THROTTLE", "SOMETHING NEW", "LOW BATTERY"):
                g.ctl("source=0\ncraft=MY QUAD\nwarn=" + w); check(g.until(lambda: has(w) and not has("MY QUAD")), "Full: warning '%s' shown, name not" % w)
            g.ctl("source=0\ncraft=MY QUAD\nmenu"); check(g.until(lambda: has("-- MAIN --") and has("SAVE/EXIT")), "Full: Betaflight's menu is complete"); g.off()
            g = Goggle("name", keep=True); g.ctl(base + "craft=MY QUAD"); g.ready(); check(g.until(lambda: not has("1250") and not has("MY QUAD"), 15), "Full: known from the first frame after a restart"); g.off()
    elif PART == "clock":
        g = Goggle("clk", NORMAL); g.ready(); [g.key("s", after=.3) for _ in range(16)]; g.key("d", after=1); g.pic("page")
        red = lambda y: (lambda q: ((q[:, :, 0] > 180) & (q[:, :, 1] < 60)).sum() > 20)(g.pic()[y - 8:y + 24, 200:245]); here = lambda what: check(g.until(lambda: red(620), 5), what)      # the main menu's arrow is at "Clock"
        def out(): g.key("d", 1.2, 2)
        here("on the Clock page")
        def change(k, n): g.key("d", after=.3); [g.key(k, after=.12) for _ in range(n)]; g.key("d", after=.4)      # the open list, n further, taken
        for i in range(6):
            change("s", 3); g.key("s"); change("s" if i % 2 else "w", 2 + i); g.key("s"); change("w", 5)            # year, month, day
            g.key("w"); change("s", 1); g.key("w"); check(g.app.poll() is None, "year and month changed (%d)" % (i + 1))
        g.key("s"); g.key("d"); [g.key("s", after=.12) for _ in range(4)]; g.pic("open"); out(); g.key("d", after=1.5); here("left with a list open, and back")
        change("s", 2); g.key("s"); change("s", 11); g.key("w"); g.pic("changed"); [g.key("s") for _ in range(7)]; g.key("d", after=.6); g.key("d", after=2.5); g.pic("set")
        now = [int(g.ini_get("clock", k) or 0) for k in ("year", "month", "day", "hour", "min", "sec")]
        import calendar; check(now[0] > 2023 and 1 <= now[1] <= 12 and 1 <= now[2] <= calendar.monthrange(now[0], now[1])[1], "Set Clock stores a real date", str(now))
        for i in range(3):      # out of the page and into the picture: the screen with the lists on it is laid out again
            out(); g.key("d", 1.2, 4); g.pic("video%d" % i); g.key("d", 1.2, 4); g.key("d", after=1.5); here("the picture and back (%d)" % (i + 1)); change("s", 1); g.key("s"); change("s", 1); g.key("w")
        out(); g.key("s", after=1); check(g.app.poll() is None and not red(620), "left the page, the menu answers"); g.off()
    elif PART == "persist":
        g = Goggle("p", CANOPY + "canopy_boot=1\n"); g.ready(); keep = {}
        for want in ("OSD View", "Canopy Boot", "Canopy Ratio"):
            g.menu_row(0 if keep else 3, want); g.key("d", after=.5); keep[want] = re.findall(r"sel='(.*?)' text='%s'" % want, g.text())[-1]; g.key("d", .9, 1)
        g.app.kill(); g.app.wait()          # the battery is pulled
        g = Goggle("p", keep=True); g.ready(); now = {}
        for want in keep: now[want] = g.menu_row(0 if now else 3, want); g.key("d", .9, 1)
        check(now == keep and keep["Canopy Boot"] == "OFF", "settings hold after the battery is pulled", str(now)); g.off()
    elif PART == "diag":
        for name, airy in (("fresh", ""), ("old-off", "profile=0\ndiag=0\ndiag_v3=0\n"), ("old-v2", "profile=3\ndiag=1\ndiag_level=0\ndiag_pos=1\n"), ("v3-saved", "profile=0\ndiag=1\ndiag_v3=1\n[airy_v3]\nlayout_0_0=\"" + "1,24,500,240,0,128,0,1;" * 3 + "0,24,72,240,0,128,0,1;" * 7 + "\"\n"), ("canopy", CANOPY + "canopy_boot=0\n")):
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
            if name == "v3-saved": check(x + w / 2 < 640 and y + h / 2 > 300, "v3-saved: the corner its old layout was in", "x=%d y=%d" % (x, y))
            check(int((abs(p[50:520] - 63).max(axis=2) <= 2).sum()) < 400, "%s: no V2 label, no widget (white on half black) on screen" % name)
            if name == "canopy": check(g.until(lambda: wing(g.pic())), "canopy: the wings stay beside it")
            g.key("s", after=.4); check(tag(g.pic()) > 300, "%s: the dial is still the channel's" % name)
            if name == "fresh":
                g.key("d", after=3); g.key("d", .9, 3); r = g.menu_row(0, "Diagnostics Pages"); titles = set()
                g.key("d", after=4)
                for i in range(7): titles |= set(re.findall(r"title='(\w+)  \d/7 \| DETAIL 1'", g.text())); g.pic("tab%d" % i); g.key("s", after=.7)
                check(titles == {"OVERVIEW", "RF", "VIDEO", "LINK", "SYSTEM", "POWER", "DEBUG"}, "all seven pages by the dial", " ".join(sorted(titles)))
            g.off()
    elif PART.startswith("diag-pos"):
        n43 = PART.endswith(":43"); L, R = (160, 1120) if n43 else (0, 1280); g = Goggle("pos", (CANOPY if n43 else CANOPY.replace("canopy_43=1", "canopy_43=0")) + "canopy_boot=0\ndiag=1\n", direct=True)
        base = "source=0\ncam43=%d\nratio43=%d\nwhoop\n" % (n43, n43); g.ctl(base); g.ready(); time.sleep(4)
        last = lambda: (lambda m: tuple(map(int, m[1:5])) + (m[5], int(m[0])))(re.findall(r"AIRY V3 panel key=(\d+) x=(-?\d+) y=(-?\d+) w=(\d+) h=(\d+) title='(.*?)'", g.text())[-1])
        def judge(what, c, level, canopy, want=None):       # the panel's rectangle against the picture, the wings and the glyphs
            def ok():
                x, y, w, h, title, key = last(); t = open(g.ctlf + ".out").read(); p = g.pic(); judge.why = "x=%d y=%d w=%d h=%d '%s'" % (x, y, w, h, title)
                q = np.pad(abs(p - 30).max(axis=2) <= 3, 20)[20 + y - 16:, 20 + x - 16:]           # its left padding, wherever the Orbit has the picture
                if not any(q[j + 8:j + h - 8, i + 2:i + 5].mean() > .97 and not q[j + 8:j + h - 8, i - 3 if i > 2 else 0].any() for i in range(3, 33) for j in range(33)): judge.why += " not drawn"; return False
                lvl = (key - 200) // 2 % 4
                short = not canopy or n43 and c >= 2 and level == 2            # Betaflight's text, or a wing in 4:3, leaves no room for all of it
                if want is None and (lvl > level or lvl != level and not short): judge.why += " another detail"; return False
                if x < L or x + w > R or y < 0 or y + h > 720: judge.why += " outside"; return False
                wings = [tuple(map(int, m)) for m in re.findall(r"wing\d=1 x=(\d+) y=(\d+) w=(\d+) h=(\d+)", t)]
                if len(wings) != 2 * canopy or any(x < a + c_ and a < x + w and y < b + d_ and b < y + h for a, b, c_, d_ in wings): judge.why += " on a wing %s" % wings; return False
                if canopy and c < 2 and (y > 100 or (x + w / 2 < 640) != (c == 0)): judge.why += " not in its corner"; return False       # up there nothing is in the way
                if (x + w / 2 < 640) != (c in (0, 2)): judge.why += " on the other side"; return False
                return want is None or want in title
            check(g.until(ok, 30), what, judge.why); g.pic(re.sub(r"\W+", "-", what))
        names = ("Top Left", "Top Right", "Bottom Left", "Bottom Right")
        for view in (1, 0):
            for c in range(4):
                for level in (0, 1, 2) if view else (0, 1): g.ctl(base + "view=%d\ncorner=%d\ndetail=%d" % (view, c, level)); judge("%s, %s, %s" % ("Canopy" if view else "Normal", names[c], ("Compact", "Standard", "Advanced")[level]), c, level, bool(view))
        g.off()
        g = Goggle("dial", CANOPY + "canopy_boot=0\n"); g.ctl(base); g.ready(); g.menu_row(3, "Diagnostics Pages"); g.key("d", after=4); views = 0
        for page in ("OVERVIEW", "RF", "VIDEO", "LINK", "SYSTEM", "POWER", "DEBUG"):        # the seven pages with the dial, every view, a corner each
            for v in range(6 if page in ("RF", "LINK") else 3):
                c = views % 4; g.ctl(base + "corner=%d\ndetail=0" % c); judge("%s view %d, %s" % (page, v + 1, names[c]), c, 1, False, page + " "); g.key("d", after=.4); views += 1
            g.key("w", after=.4)
        check(views == 27, "27 views"); g.off()
    elif PART == "whoop":
        words = lambda g: dict(re.findall(r"^(left|right) (.*)$", open(g.ctlf + ".out").read(), re.M))
        for ratio in (1, 0):
            r = "4:3" if ratio else "16:9"; g = Goggle("w%d" % ratio, CANOPY.replace("canopy_43=1", "canopy_43=%d" % ratio) + "canopy_boot=0\n", direct=True); base = "source=0\nratio43=%d\ncam43=%d\n" % (ratio, ratio); g.ctl(base + "whoop"); g.ready()
            W = r"^\[\d\.\d\dV\]\[[\d.]+A\]<CELL \d+><SAG \d+>\{(ACRO|ANGL)\}"; X = r"^\[\d+:\d\d\]\[\d+mAh\]<RC LQ \d+><DLQ \d+>\{R\d \d+MHz . PWR 25 . T4/8\}\{540p90\}$"
            check(g.until(lambda: re.search(W, words(g)["left"]) and re.search(X, words(g)["right"]) and canopy_on(g)), "%s: 1S whoop without GPS" % r, str(words(g))); time.sleep(1.5); g.pic("whoop")
            g.ctl(base); check(g.until(lambda: re.search(r"(ACRO|ANGL) . 1\d\.\dV\}", words(g)["left"]) and re.search(X, words(g)["right"])), "%s: a GPS quad: pack beside the cell, no speed, no distance" % r, str(words(g))); time.sleep(1.5); g.pic("gps-quad")
            g.ctl(base + "whoop\ncraft=X\nwarn=FAIL SAFE\nmode=99"); check(g.until(lambda: "!FAILSAFE" in words(g)["left"] and "{720p60}" in words(g)["right"]), "%s: failsafe and 720p60" % r, str(words(g))); g.pic("failsafe")
            g.ctl(base + "bare"); check(g.until(lambda: re.fullmatch(r"\{(ACRO|ANGL)\}(!DISARMED)?", words(g)["left"]) and re.fullmatch(r"<DLQ \d+>\{R\d \d+MHz . PWR 25 . T4/8\}\{540p90\}", words(g)["right"])), "%s: no cell, time, mAh or LQ element: no figure, no bar" % r, str(words(g))); time.sleep(1.5); g.pic("bare")
            g.ctl(base + "silent\nnosignal\nunlocked"); check(g.until(lambda: words(g)["left"].startswith("{FC N/A}") and not re.search(r"[\[<]", words(g)["left"] + words(g)["right"])), "%s: signal and FC gone: no figure, no bar" % r, str(words(g))); time.sleep(1); g.pic("nothing")
            g.ctl(base + "whoop"); check(g.until(lambda: re.search(X, words(g)["right"])), "%s: all of it back" % r); g.off()
finally: xv.terminate()
print("test_goggle_bugs %s: %s" % (PART, "PASS" if not fails else "FAIL (%d)" % len(fails))); sys.exit(bool(fails))
