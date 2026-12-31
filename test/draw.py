#!/usr/bin/env python3
"""draw.py: the window's picture against the program's own (SAVE IMAGE), made larger or smaller here with PIL: the same where each pixel is a whole number of the screen's
(but for 1 in the BMP's own rounding of 16-bit colours),
nearly so elsewhere; after a change of a few rows too. And a start at which a DLL throws an exception and catches it itself (-testfault throw), which ended RC1 on a user's
PC on 31 December 2026: MMBasic must go on. All of it is done twice: as it is, and with -direct2d. Then -direct2d with a copy of the exe that cannot find
Direct2D, which must draw all the same. Pictures: %TEMP%/mmb4w/draw."""
import os, sys, time, shutil, threading
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(HERE) + "/tools"); sys.dont_write_bytecode = True
import shot
from PIL import Image, ImageChops, ImageStat
T = os.path.join(os.environ["TEMP"], "mmb4w", "draw"); os.makedirs(T, exist_ok=True); out = {}
P = '''Mode %s
Cls RGB(BLUE)
For i% = 0 To 60
  Line i% * 9, 0, MM.HRes - 1, i% * 7, 1, RGB(i% * 4, 255 - i% * 4, 99)
Next
Text 5, 5, "Maximite", , 2, 1, RGB(WHITE), 0
Box 0, 0, MM.HRes, MM.VRes, 1, RGB(RED)
Pause 200
Line 0, MM.VRes \\ 2, MM.HRes - 1, MM.VRes \\ 2, 1, RGB(YELLOW)
Pixel MM.HRes - 1, MM.VRes - 1, RGB(WHITE)
Save Image "p.bmp"
Open "done" For Output As #1 : Close #1
Do : Loop
'''
MODES = {"800x600": "1,16", "640x480": "8,8", "320x240": "7,12", "1280x720": "11,8", "848x480": "10,8", "1920x1080": "16,8"}
def one(k, name, mon, d2d):
    h = T + "/h%d" % k; shutil.rmtree(h, ignore_errors=True); os.makedirs(h, exist_ok=True); open(h + "/t.bas", "w").write(P.replace("%s", MODES[name], 1))
    r = shot.Run(home=h, port=3300 + k, args=["-local"] + (["-monitor", mon] if mon != "this" else []) + (["-direct2d"] if d2d else [])); o = ""; end = time.time() + 8
    while not o.rstrip().endswith(">") and time.time() < end: o += r.read(.2)
    time.sleep(1); was = o + r.read(.2); r.send('RUN "t.bas"'); o = ""; end = time.time() + 8
    while not os.path.exists(h + "/done") and time.time() < end: o += r.read(.2)
    time.sleep(.5); a = shot.shot(r.h, T + "/%s_%s%s.png" % (name, mon, "_d2d" if d2d else "")).convert("RGB"); r.close(); W, H = a.size
    if not os.path.exists(h + "/done"): raise OSError("the program did not finish: %r, then %r; %s" % (was[-80:], o[-300:], open(r.log).read()[-300:]))
    p = Image.open(h + "/p.bmp").convert("RGB"); w, h_ = p.size; nw, nh = {"320x240": (640, 480)}.get(name, (w, h_)); s = min(W / nw, H / nh)
    if s >= 1 and s % 1 < .02: s = int(s)
    pw, ph = int(nw * s + .5), int(nh * s + .5); x, y = (W - pw) // 2, (H - ph) // 2; whole = pw % w == 0 and ph % h_ == 0
    q = p.resize((pw, ph), Image.NEAREST) if whole else p.resize((w * max(1, -(-pw // w)), h_ * max(1, -(-ph // h_))), Image.NEAREST).resize((pw, ph), Image.BILINEAR)
    b = Image.new("RGB", a.size); b.paste(q, (x, y)); d = ImageStat.Stat(ImageChops.difference(a, b)); e = max(d.mean); m = max(z[1] for z in d.extrema)
    ok = d2d == ("drawn by Direct2D" in open(r.log).read()) and len(p.getcolors(1 << 24)) > 5 and (m <= (name == "800x600") if whole else e < 5)
    out[k] = ok, "%-5s %-8s %-9s on %-9s window %4d x %-4d %s: the mean difference %.2f, the most %d" % ("ok" if ok else "WRONG", "Direct2D" if d2d else "plain", name, mon, W, H, "whole pixels" if whole else "mixed       ", e, m)
q = list(enumerate((n, m, d) for d in (0, 1) for m in ("this", "1366x768") for n in MODES)); l = threading.Lock()
def work():
    while True:
        with l:
            if not q: return
            k, (n, m, d) = q.pop(0)
        try: one(k, n, m, d)
        except Exception as x: out[k] = False, "WRONG %s on %s%s: %r" % (n, m, " Direct2D" if d else "", x)
ts = [threading.Thread(target=work) for _ in range(6)]; [t.start() for t in ts]; [t.join() for t in ts]
for k in sorted(out): print(out[k][1])
r = shot.Run(home=T + "/ht", port=3399, args=["-local", "-testfault", "throw"]); time.sleep(1.5); r.read(.3); r.send("Print 6 * 7"); o = r.read(.6); L = open(r.log, errors="replace").read()
ok = r.p.poll() is None and "42" in o and "was caught, and this went on" in L; r.close(); print("ok   " if ok else "WRONG", "an exception that a DLL throws and catches")
b = open(os.path.dirname(HERE) + "/MMBasic.exe", "rb").read(); n = "d2d1.dll\0".encode("utf-16le"); assert b.count(n) == 1
exe = T + "/no_d2d.exe"; open(exe, "wb").write(b.replace(n, "d2d9.dll\0".encode("utf-16le")))
r = shot.Run(exe=exe, home=T + "/hn", port=3398, args=["-local", "-direct2d"]); time.sleep(2.5); r.read(.3); a = shot.shot(r.h, T + "/no_d2d.png").convert("RGB"); L = open(r.log, errors="replace").read()
go = r.p.poll() is None and "Direct2D would not work" in L and len(a.getcolors(1 << 24)) > 2; r.close(); print("ok   " if go else "WRONG", "-direct2d without Direct2D: drawn all the same"); ok = ok and go
bad = sum(not v[0] for v in out.values()) + (not ok); print(bad, "wrong"); sys.exit(bool(bad))
