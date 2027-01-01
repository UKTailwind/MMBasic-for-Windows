#!/usr/bin/env python3
"""xwin.py [part ...]: the Linux program's window, on hidden screens (tools/xshot.py): its size on several monitors, the picture against the program's own, the keyboard with
four layouts, the mouse and the program that holds it, the clipboard, the title, the questions, the place that is kept, full screen, the reset key, the controllers, the sound."""
import os, re, shutil, struct, subprocess, sys, threading, time, traceback, zlib
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
import numpy as np
import xshot
from xshot import T, Desk, Run, png
from job import tie
bad = []; lock = threading.Lock()
def check(n, ok, what=""):
    with lock: print("%-5s %s%s" % ("ok" if ok else "WRONG", n, "" if ok else "   " + repr(what)[-500:]), flush=True)
    if not ok: bad.append(n)
def bas(r, n, t): open(os.path.join(r.home, n), "w").write(t)
def until(f, t=4):
    e = time.time() + t
    while time.time() < e:
        x = f()
        if x: return x
        time.sleep(.05)
    return f()

# ---- sizes: the monitor, the MODE, what the window should be
MODES = {"800x600": "1,16", "640x480": "8,8", "320x240": "7,12", "1280x720": "11,8", "848x480": "10,8", "1920x1080": "16,8"}
def sizes(port):
    for i, (mon, want) in enumerate((("1280x720", {"320x240": (640, 480), "800x600": (800, 600), "1920x1080": (1201, 676)}), ("1920x1080", {"320x240": (1280, 960), "800x600": (800, 600), "1280x720": (1280, 720), "1920x1080": (1841, 1036)}),
                                     ("3840x2160", {"320x240": (2560, 1920), "800x600": (2400, 1800), "1920x1080": (1920, 1080)}), ("1366x768", {"640x480": (640, 480), "1920x1080": (1287, 724)}))):
        r = Run(size=mon, port=port + i); r.read(3)
        for m, w in want.items(): r.cmd("MODE " + MODES[m], 2); time.sleep(.4); p = r.place(); check("%s on %s" % (m, mon), tuple(p[2:]) == w, p)
        r.close()

# ---- the picture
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
def bmp(n):
    b = open(n, "rb").read(); at, w, h, bits = struct.unpack("<I", b[10:14])[0], *struct.unpack("<ii", b[18:26]), struct.unpack("<H", b[28:30])[0]; row = (w * bits // 8 + 3) & ~3
    if bits <= 8:
        pal = np.frombuffer(b, np.uint8, at - 54, 54).reshape(-1, 4)[:, 2::-1]; d = b[at:]; z = np.zeros((h, w), np.uint8); i = x = y = 0; assert struct.unpack("<I", b[30:34])[0] == (1 if bits == 8 else 2)
        while True:                             # (RLE8, RLE4)
            n, v = d[i], d[i + 1]; i += 2
            if n: z[y, x:x + n] = v if bits == 8 else np.tile([v >> 4, v & 15], n // 2 + 1)[:n]; x += n
            elif v == 0: x = 0; y += 1
            elif v == 1: break
            elif v == 2: x += d[i]; y += d[i + 1]; i += 2
            else: k = v if bits == 8 else (v + 1) // 2; q = np.frombuffer(d, np.uint8, k, i); z[y, x:x + v] = q if bits == 8 else np.stack([q >> 4, q & 15], 1).ravel()[:v]; x += v; i += k + (k & 1)
        return pal[z][::-1]
    a = np.frombuffer(b, np.uint8, row * abs(h), at).reshape(abs(h), row)[:, :w * 3].reshape(abs(h), w, 3)[:, :, ::-1]; return a[::-1] if h > 0 else a
def smooth(a, w, h):                            # as the window's: sharp inside, two mixed where one ends within a pixel of the screen
    for ax, n in ((0, h), (1, w)):
        f = a.shape[ax]; k = n / f; p = (np.arange(n) + .5) / k - .5; i = np.floor(p).astype(int); t = p - i
        if k > 1: t = np.clip((t - .5) * k + .5, 0, 1)
        j = np.clip(i + 1, 0, f - 1); i = np.clip(i, 0, f - 1); t = t.reshape((-1, 1, 1) if ax == 0 else (1, -1, 1)); a = np.take(a, i, ax) * (1 - t) + np.take(a, j, ax) * t
    return a
def drawing(port, card, second):
    for i, (mon, names) in list(enumerate((("1920x1080", ("800x600", "640x480", "320x240", "1920x1080")), ("1100x700", ("1280x720", "848x480", "1920x1080")))))[second:second + 1]:
        for j, name in enumerate(names):
            r = Run(size=mon, port=port + i * 8 + j, args=["-card"] if card else ["-software"]); r.read(3); bas(r, "t.bas", P.replace("%s", MODES[name], 1)); r.send('RUN "t.bas"'); until(lambda: os.path.exists(r.home + "/done"), 8); time.sleep(.7)
            a = r.grab().astype(int); r.shot("x_%s_%s%s.png" % (name, mon, "_card" if card else "")); p = bmp(r.home + "/p.bmp").astype(float); nw, nh = (640, 480) if name == "320x240" else p.shape[1::-1]; H, W = a.shape[:2]; s = min(W / nw, H / nh); pw, ph = int(nw * s + .5), int(nh * s + .5)
            b = np.zeros(a.shape); y, x = (H - ph) // 2, (W - pw) // 2; b[y:y + ph, x:x + pw] = smooth(p, pw, ph); d = abs(a - b); whole = pw % p.shape[1] == 0 and ph % p.shape[0] == 0; L = r.logged()
            check("%s %s on %s, %d x %d: mean %.2f, most %.0f" % ("card" if card else "plain", name, mon, W, H, d.mean(), d.max()), card == ("drawn by opengl" in L) and (d.max() <= (name == "800x600") if whole else d.mean() < 5) and len(np.unique(a.reshape(-1, 3), axis=0)) > 5, L[-300:])
            r.close()

# ---- the keyboard: X's own numbers for the keys
KEYS = '''DO
k$ = INKEY$
IF k$ <> "" THEN PRINT "<"; STR$(ASC(k$)); ">";
LOOP
'''
DOWN = '''DO
k = KEYDOWN(1)
IF k <> was THEN was = k : IF was THEN PRINT "<"; STR$(was); ">";
LOOP
'''
def keyboard(port, *lays):                      # (KEYDOWN empties what INKEY$ would give, so it has a program of its own)
    k = Desk("1280x720"); r = Run(k, port=port); r.read(3); bas(r, "k.bas", KEYS); bas(r, "d.bas", DOWN); S, A = 50, 108       # (Shift, AltGr)
    def press(*c): [k.do("keydown", x) for x in c]; time.sleep(.04); [k.do("keyup", x) for x in c[::-1]]; time.sleep(.06); return r.read(.12)
    def codes(o): return [int(x) for x in re.findall(r"<(\d+)>", o)]
    for lay, tests in (("us", (((11,), "2"), ((S, 11), "@"), ((S, 48), '"'), ((24,), "q"), ((51,), "\\"))), ("gb", (((S, 11), '"'), ((S, 48), "@"), ((51,), "#"), ((94,), "\\"), ((S, 51), "~"), ((S, 10), "!"))),
                       ("de", (((29,), "z"), ((52,), "y"), ((A, 24), "@"), ((A, 17), "["), ((A, 20), "\\"), ((S, 11), '"'), ((S, 16), "/"), ((A, 94), "|"))), ("fr", (((24,), "a"), ((38,), "q"), ((S, 10), "1"), ((A, 19), "@"), ((58,), ",")))):
        if lay not in lays: continue
        subprocess.run(["setxkbmap", lay], env=k.env); time.sleep(.6)
        for n in "kd":
            r.send('RUN "%s.bas"' % n); r.read(.6)
            for c, w in tests: o = press(*c); check("%s: key %s gives %s, %s" % (lay, "+".join(map(str, c)), w, "KEYDOWN" if n == "d" else "INKEY$"), codes(o)[:1] == [ord(w)] if n == "k" else ord(w) in codes(o), o)
            if n == "d": r.send("\x03"); r.read(.5); r.send('RUN "k.bas"'); r.read(.6)
            else: r.send("\x03"); r.read(.5)
        if lay == "de":
            press(49); o = press(65); check("de: ^ and the space bar", codes(o) == [94], o); press(49); o = press(54); check("de: ^ and c, which join: no letter below 128", 94 not in codes(o), o)
            press(49); o = press(53); check("de: ^ and x, which do not", codes(o) == [94, 120], o)
        r.send("\x03"); r.read(.5)
    if "gb" not in lays: r.close(); k.close(); return
    subprocess.run(["setxkbmap", "us,de"], env=k.env); time.sleep(.5); r.send('RUN "k.bas"'); r.read(.8); o = press(29); check("us and de: the first", codes(o) == [121], o)
    subprocess.run(["setxkbmap", "de,us"], env=k.env); time.sleep(.5); o = press(29); check("the other way round, while a program runs", codes(o) == [122], o)
    subprocess.run(["setxkbmap", "gb"], env=k.env); time.sleep(.5)
    for n, c, w in (("Up", 111, 128), ("Down", 116, 129), ("Left", 113, 130), ("Right", 114, 131), ("F1", 67, 145), ("F12", 96, 156), ("Home", 110, 134), ("End", 115, 135), ("Page Up", 112, 136), ("Page Down", 117, 137), ("Insert", 118, 132), ("Delete", 119, 127), ("Esc", "Escape", 27), ("Tab", 23, 9), ("Backspace", 22, 8)):
        o = press(c); check("%s gives %d" % (n, w), codes(o) == [w], o)
    o = press(36); check("Enter gives 13, 10", codes(o) == [13, 10], o)
    o = press(37, 38); check("Ctrl+A", codes(o) == [1], o); o = press(66) + press(38) + press(66); check("Caps Lock", codes(o) == [65], o)
    k.do("keydown", 38); time.sleep(1.6); k.do("keyup", 38); o = r.read(.3); check("a key held repeats", len(codes(o)) > 6, o)
    o = press(37, 54); check("Ctrl+C stops the program", o.rstrip().endswith(">"), o)
    o = r.read(.3); k.do("type", "--delay", "12", "Print 6 * 7, \"It's {[(#~@)]}\""); r.key("Return"); o = r.read(1.5); check("typed as a person would", " 42" in o and "It's {[(#~@)]}" in o.split("\n")[-2], o)
    for d in "0", "2", "12", "25", "60": k.do("type", "--delay", d, 'Print "aabb 1122 hello MM 3000"'); r.key("Return"); o = r.read(.8); check("the same letter twice, %s ms apart" % d, "aabb 1122 hello MM 3000" in o.split("\n")[1:][0], o)
    r.close(); k.close()

# ---- the mouse
REL = '''MODE 1,8
CONTROLLER MOUSE OPEN 2
MOUSE SET 2,400,300:PAUSE 100
PRINT "go"
DO
x=DEVICE(MOUSE 2,X):y=DEVICE(MOUSE 2,Y)
IF x<>400 OR y<>300 THEN MOUSE SET 2,400,300:INC a,x-400:INC b,y-300:INC n
b2=DEVICE(MOUSE 2,L):IF b2<>b1 THEN b1=b2:PRINT "L";b1
LOOP UNTIL INKEY$<>""
PRINT "sum";a;b;" moves";n
'''
def mouse(port):
    k = Desk("1920x1080"); r = Run(k, port=port); r.read(3); r.cmd("CONTROLLER MOUSE OPEN 2"); X, Y, W, H = r.place(); s = W / 800; at = lambda x, y: k.do("mousemove", X + int(x * s + s / 2), Y + int(y * s + s / 2)); num = lambda o: [int(x) for x in re.findall(r"-?\d+", o.split("\n", 1)[1])]
    get = lambda w: num(r.cmd("PRINT " + ", ".join("DEVICE(MOUSE 2,%s)" % x for x in w)))
    for p in ((100, 50), (400, 300), (799, 599), (0, 0)): at(*p); time.sleep(.15); q = get("XY"); check("the mouse at %d, %d" % p, q == list(p), q)
    at(200, 200)
    for b, n in ((1, "L"), (3, "R"), (2, "M")):
        k.do("mousedown", b); time.sleep(.1); a = get(n); k.do("mouseup", b); time.sleep(.1); c = get(n); check("button " + n, a == [1] and c == [0], (a, c))
    w0 = get("W"); [k.do("click", 4) for _ in range(3)]; time.sleep(.1); w1 = get("W"); [k.do("click", 5) for _ in range(2)]; time.sleep(.1); w2 = get("W"); check("the wheel", abs(w1[0] - w0[0]) == 3 and abs(w2[0] - w1[0]) == 2 and (w1[0] - w0[0]) * (w2[0] - w1[0]) < 0, (w0, w1, w2))
    r.cmd("MOUSE SET 2, 300, 200"); time.sleep(.2); l = dict(x.split("=") for x in k.do("getmouselocation", "--shell").split()); q = get("XY"); check("MOUSE SET moves the desktop's pointer", (int(l["X"]) - X) // s == 300 and (int(l["Y"]) - Y) // s == 200 and q == [300, 200], (l, q))
    bas(r, "rel.bas", REL)
    for steps, d in ((100, 3), (40, 12), (150, 1)):
        at(400, 300); time.sleep(.1); r.send('RUN "rel.bas"'); r.read(1.2, b"go"); time.sleep(.3)
        subprocess.run(["xdotool"] + ["mousemove_relative", str(d), "0", "sleep", "0.008"] * steps, env=k.env); time.sleep(.3); r.send("x"); o = r.read(1); m = re.search(r"sum\s*(-?\d+)\s*(-?\d+)", o); want = steps * d / s
        check("a game that holds the mouse, %d moves of %d: %s, should be %.0f" % (steps, d, m and m[1], want), m and abs(int(m[1]) - want) <= max(3, want * .03) and int(m[2]) == 0, o)
        time.sleep(1.3)
    r.send('RUN "rel.bas"'); r.read(1.2, b"go"); subprocess.run(["xdotool"] + ["mousemove_relative", "2", "0", "sleep", "0.01"] * 20, env=k.env); time.sleep(.4); t = k.do("getwindowname", r.w); r.shot("held.png"); check("the title says how to free it", "Ctrl+Alt frees the mouse" in t, t)
    k.do("keydown", 37); k.do("keydown", 64); k.do("keyup", 64); k.do("keyup", 37); time.sleep(.3); t = k.do("getwindowname", r.w); r.shot("free.png"); check("Ctrl+Alt frees it", "click the picture" in t and "the mouse is free" in r.logged(), t)
    k.do("mousemove", X + 30, Y + 30); time.sleep(.1); k.do("mousemove", X + 200, Y + 90); time.sleep(.2); l = dict(x.split("=") for x in k.do("getmouselocation", "--shell").split()); check("the pointer is the desktop's own then", (int(l["X"]), int(l["Y"])) == (X + 200, Y + 90), l)
    r.read(.2); k.do("mousedown", 1); time.sleep(.1); k.do("mouseup", 1); time.sleep(.3); o = r.read(.3); t = k.do("getwindowname", r.w); check("a click gives it back", "Ctrl+Alt frees" in t and re.search(r"L\s*1", o), (t, o)); r.send("x"); o = r.read(1); time.sleep(1.5); t = k.do("getwindowname", r.w); check("at the prompt it is nobody's", "mouse" not in t, t); r.close(); k.close()

def helper(n):                                  # xclip.c, built
    x = T + "/xclip_" + n; e = subprocess.run(["gcc", "-O1", "-w", "-o", x, HERE + "/xclip.c", "-lX11"], capture_output=True, text=True).stderr
    if not os.path.exists(x): raise OSError(e)
    return x
# ---- the clipboard, with another program's (xclip.c)
def clipboard(port):
    k = Desk("1280x720"); r = Run(k, port=port); r.read(3); x = helper("c")
    def put(t): p = tie(subprocess.Popen([x, "put"], env=k.env, stdin=subprocess.PIPE, stdout=subprocess.PIPE)); p.stdin.write(t.encode()); p.stdin.close(); p.stdout.readline(); time.sleep(.1)
    def got(t="UTF8_STRING"): return subprocess.run([x, "get", t], env=k.env, capture_output=True).stdout
    put("PRINT 6*7"); r.key("ctrl+v"); a = r.read(.3); r.key("Return"); b = r.read(.4); check("prompt: Ctrl+V, then Enter", "PRINT 6*7" in a and "42" in b, (a, b))
    put("PRINT 100+1\r\nPRINT \u201ctwo\u201d; 2\u20131\r\n"); r.key("shift+Insert"); a = r.read(.6); check("prompt: Shift+Insert, two lines, a web page's quotes and dash", "101" in a and "two 1" in a, a)
    put("PRINT 200+2\nPRINT\t3*3\n"); r.key("ctrl+shift+v"); a = r.read(.6); check("prompt: Ctrl+Shift+V, LF ends and a tab", "202" in a and "\r\n 9" in a, a)
    prog = "".join("' line %d %s\n" % (i, "x" * (i % 60)) for i in range(1, 41)) + 'FOR i = 1 TO 3\n  PRINT "hello"; i\nNEXT\nEND'
    r.send('AUTOSAVE "lf.bas"'); r.read(.6); put(prog); r.key("ctrl+v"); r.read(1); r.key("F1"); r.read(1); f = open(r.home + "/lf.bas", "rb").read(); check("AUTOSAVE", f.replace(b"\r\n", b"\n") == prog.encode(), f[-90:])
    a = r.cmd('RUN "lf.bas"', 1); check("AUTOSAVE: the program runs", "hello 3" in a, a)
    bas(r, "in.bas", 'INPUT "n"; a$\nLINE INPUT "l"; b$\nPRINT "[";a$;"][";b$;"]"\n'); r.send('RUN "in.bas"'); r.read(.5); put("first\r\nsecond, with a comma\r\n"); r.key("ctrl+v"); a = r.read(.6); check("INPUT and LINE INPUT", "[first][second, with a comma]" in a, a)
    two = "IF a THEN\r\n    PRINT \u2018x\u2019\r\n\tPRINT 1\r\nENDIF\r\n"; want = b"IF a THEN\n    PRINT 'x'\n\tPRINT 1\nENDIF\n"; disk = lambda n: open(r.home + "/" + n, "rb").read().replace(b"\r\n", b"\n")
    for i, key in enumerate(("ctrl+v", "shift+Insert", "ctrl+shift+v", "F5")): n = "e%d.bas" % i; bas(r, n, "' top\n"); put(two); r.send('EDIT "%s"' % n); r.read(1); r.key(key); r.read(.4); r.key("F1"); r.read(.8); f = disk(n); check("editor: %s: the text as it was" % key, f.startswith(want + b"' top"), f)
    bas(r, "c.bas", "one\ntwo\nthree\n"); r.send('EDIT "c.bas"'); r.read(1); [(r.key(x), r.read(.25)) for x in (70, "Down", "Down", "F5")]     # (70: F4. By its name xdotool presses Alt+F4); g = got(); check("editor: copied text is on the clipboard", g == b"one\ntwo\n", g)
    put("NEWER "); r.key("ctrl+v"); r.read(.4); r.key("F1"); r.read(.8); f = disk("c.bas"); check("editor: text of another program after that is pasted instead", b"NEWER " in f, f)
    r.send('EDIT "c.bas"'); r.read(1); [(r.key(x), r.read(.25)) for x in (70, "Down", "F5", "Home")]; r.key("ctrl+v"); r.read(.3); r.key("F1"); r.read(.8); f = disk("c.bas"); check("editor: its own copied text is pasted as it was", f.count(b"one\n") == 2 or f.count(b"NEWER") == 2, f)
    r.cmd("CLS RGB(RED)"); time.sleep(.3); r.key("ctrl+shift+c"); time.sleep(.4); b = got("image/png")
    if b[:8] != b"\x89PNG\r\n\x1a\n": check("Ctrl+Shift+C: the picture", False, (b[:40], r.logged()[-200:]))
    else:
        w, h = struct.unpack(">II", b[16:24]); i = b.index(b"IDAT"); n = struct.unpack(">I", b[i - 4:i])[0]; d = np.frombuffer(zlib.decompress(b[i + 4:i + 4 + n]), np.uint8).reshape(h, w * 3 + 1)[:, 1:].reshape(h, w, 3); a = r.grab()
        ok = zlib.crc32(b[i:i + 4 + n]) == struct.unpack(">I", b[i + 4 + n:i + 8 + n])[0]; check("Ctrl+Shift+C: the picture, a PNG of %d x %d" % (w, h), ok and a.shape == d.shape and (abs(a.astype(int) - d).max(2) > 0).mean() < .01, (a.shape, d.shape, ok))
    a = r.cmd("PRINT 3+4"); check("the prompt after it all", " 7" in a, a); r.close(); k.close()

# ---- the title, the questions, the place, full screen, the reset key
def full(port):                                 # with a window manager, of a kind
    k = Desk("1920x1080"); w = tie(subprocess.Popen([helper("w"), "wm"], env=k.env, stdout=subprocess.PIPE)); w.stdout.readline(); r = Run(k, port=port); r.read(3); a = r.place(); check("a desktop with a bar and titles: 800 x 600 whole", a[2:] == [800, 600] and "810 x 635 outside" in r.logged(), (a, r.logged()[-400:]))
    r.cmd("MODE 7,12"); time.sleep(.5); a = r.place(); check("320 x 240: twice", a[2:] == [1280, 960], a); r.key("alt+Return"); time.sleep(.8); f = r.place(); r.shot("full.png"); r.key("alt+Return"); time.sleep(.8); g = r.place(); check("Alt+Enter: full screen, and back", f == [0, 0, 1920, 1080] and g == a, (a, f, g))
    r.key("alt+Return"); time.sleep(.8); r.cmd("MODE 1,8"); time.sleep(.5); f = r.place(); r.key("alt+Return"); time.sleep(.8); g = r.place(); check("another MODE meanwhile", f == [0, 0, 1920, 1080], (f, g)); check("... and its size after", g[2:] == [800, 600], g)
    k.do("windowsize", "--sync", r.w, 700, 500); time.sleep(1.5); r.key("alt+Return"); time.sleep(.8); f = r.place(); r.key("ctrl+alt+Return"); time.sleep(1.1); g = r.place(); check("Ctrl+Alt+Enter in the full screen: the best size", f == [0, 0, 1920, 1080] and g[2:] == [800, 600], (f, g)); r.close()
    r = Run(k, port=port, size="1280x720"); r.read(3); r.cmd("MODE 16,8"); time.sleep(.5); a = r.place(); check("1920 x 1080 on a monitor of that size: made smaller, not full screen", a[2] < 1920 and a[3] <= 1080 - 40 - 35 and abs(a[2] / a[3] - 16 / 9) < .01, a); r.close(); w.kill(); k.close()
def pads(port):
    r = Run(port=port, args=["-testpad"]); time.sleep(1.5); r.read(.5); bas(r, "g.bas", 'PRINT DEVICE(GAMEPAD 3,T);DEVICE(GAMEPAD 4,T)\nt=TIMER\nDO\nFOR c=3 TO 4\ns=s OR DEVICE(GAMEPAD c,B)\nNEXT\nLOOP UNTIL TIMER-t>2500\nPRINT "seen ";HEX$(s)\n'); o = r.cmd('RUN "g.bas"', 6); check("a controller's buttons", re.search(r"seen [0-9A-F]*7DFF", o), o); r.close()
def reset(port):
    k = Desk("1920x1080"); home = T + "/home%d" % port; shutil.rmtree(home, ignore_errors=True); os.makedirs(home)
    r = Run(k, home=home, port=port); r.read(3); time.sleep(.5)
    for n, p in (("a loop", "Do : Loop"), ("INPUT", "Input a$"), ("sound", "Play Tone 440, 550\nDo : a = Sin(a + 1) : Loop"), ("files", 'Do\nOpen "x" For Output As #1\nFor i = 1 To 500 : Print #1, i : Next\nClose #1\nLoop'), ("an interrupt that never ends", "SetTick 50, t\nDo : Loop\nSub t\nDo : Loop\nEnd Sub")):
        bas(r, "p.bas", p + "\n"); r.send('RUN "p.bas"'); time.sleep(.6); r.read(.1); r.key("ctrl+alt+r"); o = r.read(5); o += r.read(.6) if "Mather" not in o else ""; time.sleep(.3); r.read(.2); o2 = r.cmd("Print 6 * 7"); check("Ctrl+Alt+R in " + n, "Mather" in o and "42" in o2, (o[-200:], o2))
    r.close(); r = Run(k, home=home, port=port, args=["-testfault", "h"]); time.sleep(4); r.read(.2); r.send("Print 6 * 7"); a = r.read(.6); r.key("ctrl+alt+r"); o = r.read(5); r.read(.5); b = r.cmd("Print 6 * 7"); check("Ctrl+Alt+R when nothing answers, the interrupts off", "42" not in a and "42" in b, (a, o[-100:], b)); r.close()
    r = Run(k, home=home, port=port, args=["-testfault", "w"]); time.sleep(4); r.read(.2); r.send("Print 6 * 7"); a = r.read(.6); r.key("ctrl+alt+r"); o = r.read(5); r.read(.5); b = r.cmd("Print 6 * 7"); check("Ctrl+Alt+R when nothing answers, in a call of Linux's that never returns", "42" not in a and "42" in b, (a, o[-100:], b)); r.close()
    k.close()
def window(port):
    k = Desk("1920x1080"); home = T + "/home%d" % port; shutil.rmtree(home, ignore_errors=True); os.makedirs(home); r = Run(k, home=home, port=port); r.read(3); a = r.place(); name = lambda: k.do("getwindowname", r.w).strip(); time.sleep(1.2)
    k.do("windowmove", "--sync", r.w, a[0] + 60, a[1] + 40); time.sleep(.3); b = r.place(); time.sleep(2.4); bas(r, "tune.bas", "Print 1\n"); r.cmd('RUN "tune.bas"'); time.sleep(1.3); check("the program's name", name() == "tune.bas - MMBasic", name())
    r.key("alt+F4"); check("closes at once at the prompt", until(lambda: r.p.poll() is not None, 3) and r.p.poll() == 0, r.p.poll()); r.close()
    r = Run(k, home=home, port=port); r.read(3); c = r.place(); check("the same place", b == c and b[0] == a[0] + 60, (a, b, c)); time.sleep(1.2)
    k.do("windowsize", "--sync", r.w, 700, 500); time.sleep(2.6); d = r.place(); r.shot("sized.png"); r.send('EDIT "tune.bas"'); time.sleep(.8); r.c.send("abc"); time.sleep(.5); r.read(.2)
    box = lambda: [w for w in re.findall(r"(0x[0-9a-f]+) \"MMBasic\"", subprocess.run(["xwininfo", "-root", "-tree"], env=k.env, capture_output=True, text=True).stdout) if int(w, 16) != int(r.w)]
    r.key("alt+F4"); q = until(box, 3); png(k.grab(), T + "/question.png"); check("asks when text is not saved", bool(q) and r.p.poll() is None, subprocess.run(["xwininfo", "-root", "-tree"], env=k.env, capture_output=True, text=True).stdout)
    if q: k.do("windowfocus", "--sync", q[0]); k.do("key", "Escape"); time.sleep(.5)
    check("Esc: it goes on", r.p.poll() is None and not box()); k.do("windowfocus", "--sync", r.w); r.key("alt+F4"); q = until(box, 3)
    if q: g = [int(x) for x in re.findall(r"Absolute upper-left [XY]:\s+(-?\d+)", subprocess.run(["xwininfo", "-id", q[0]], env=k.env, capture_output=True, text=True).stdout)]; k.do("mousemove", g[0] + 260, g[1] + 73); time.sleep(.2); k.do("click", 1); time.sleep(.6)
    ended = r.p.poll()
    check("OK: it closes", ended == 0, ended); r.close()
    r = Run(k, home=home, port=port); r.read(3); e = r.place(); check("the size too", d == e and d[2:] == [700, 500], (d, e))
    r.key("ctrl+alt+Return"); time.sleep(.5); e = r.place(); check("Ctrl+Alt+Enter: the best size again", e[2:] == a[2:], (a, e)); time.sleep(1.6); r.cmd("Print 1"); r.close(); r = Run(k, home=home, port=port); r.read(3); e = r.place(); check("which is kept", e[2:] == a[2:], (a, e))
    r.close(); shutil.rmtree(home); os.makedirs(home)
    k.close()

# ---- the sound, as SDL hands it on: written to a file instead (SDL's disk driver)
def sound(port):
    k = Desk("800x600"); f = T + "/sound%d.raw" % port; k.env = k.env | {"SDL_AUDIODRIVER": "disk", "SDL_DISKAUDIOFILE": f}
    if os.path.exists(f): os.remove(f)
    r = Run(k, port=port, mute=False); r.read(3); time.sleep(.5); r.cmd("PLAY TONE 1000, 500, 1500"); time.sleep(2.2); ms = r.cmd("PRINT MM.INFO$(SOUND)"); r.close(); a = np.fromfile(f, np.int16).reshape(-1, 2).astype(float); L = r.logged()
    on = np.where(abs(a).max(1) > 500)[0]
    if not len(on): return check("the sound device is given the tone", False, (len(a), L[-300:]))
    b = a[on[0]:on[-1] + 1]; n = len(b); m = b[n // 4:n // 4 + 32768]; fr = [np.argmax(abs(np.fft.rfft(m[:, c] * np.hanning(len(m))))) * 44100 / len(m) for c in (0, 1)]; gap = max(np.diff(np.where(abs(b).max(1) > 500)[0]))
    check("the tone: %.0f and %.0f Hz for %.2f s, the longest gap %d samples" % (*fr, n / 44100, gap), sorted(round(x / 10) for x in fr) == [50, 100] and abs(n / 44100 - 1.5) < .05 and gap < 30, L[-300:])
PARTS = {"sizes": (sizes, 4600), "plain": (lambda p: drawing(p, False, 0), 4620), "plain2": (lambda p: drawing(p, False, 1), 4620), "card": (lambda p: drawing(p, True, 0), 4640), "card2": (lambda p: drawing(p, True, 1), 4640),
    "keys_us_fr": (lambda p: keyboard(p, "us", "fr"), 4660), "keys_de": (lambda p: keyboard(p, "de"), 4661), "keys_gb": (lambda p: keyboard(p, "gb"), 4662), "mouse": (mouse, 4665), "clipboard": (clipboard, 4670), "window": (window, 4675), "full": (full, 4676), "pads": (pads, 4677), "reset": (reset, 4678), "sound": (sound, 4680)}
def go(n):
    t = time.time()
    try: PARTS[n][0](PARTS[n][1])
    except Exception: check(n + " came to its end", False, traceback.format_exc())
    print("%s: %.0f s" % (n, time.time() - t), flush=True)
ts = [threading.Thread(target=go, args=(n,)) for n in (sys.argv[1:] or PARTS)]; [t.start() for t in ts]; [t.join() for t in ts]
print("%d wrong" % len(bad)); sys.exit(bool(bad))
