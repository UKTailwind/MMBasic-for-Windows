#!/usr/bin/env python3
"""reset.py: the reset key, Ctrl+Alt+R, whatever MMBasic is doing; and the keys as an app reads them (keys_raw): F11 and F12 in the Amiga app, if its files are in
Documents/MMBasic/amiga. The keys are sent to a window behind the others; the held mouse needs a real one (HANDS_ON_TESTS.md)."""
import os, sys, time, shutil, threading, random
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(HERE) + "/tools"); sys.dont_write_bytecode = True
import shot
T = os.path.join(os.environ["TEMP"], "mmb4w", "reset%d" % os.getpid()); os.makedirs(T); AM = os.path.expanduser("~/Documents/MMBasic/amiga/"); out = []
if not os.path.isdir(AM): AM = "D:/Users/peter/Documents/MMBasic/amiga/"
def key(r):
    for v in (0x11, 0x12): shot.press(r.h, v, up=False)
    shot.press(r.h, 0x52)
    for v in (0x12, 0x11): shot.press(r.h, v, down=False)
def back(r, t=6):                               # the banner again, and the prompt works
    o = ""; end = time.time() + t
    while time.time() < end and not ("Mather" in o and o.rstrip().endswith(">")): o += r.read(.1)
    time.sleep(.6); r.read(.2); r.send("Print 6 * 7"); return "Mather" in o and "42" in r.read(.6) and r.p.poll() is None
def start(k, *a, files={}):
    h = T + "/h%d" % k; os.makedirs(h)
    for n, t in files.items(): os.makedirs(os.path.dirname(h + "/" + n), exist_ok=True); shutil.copy(t, h + "/" + n) if os.path.exists(t) else open(h + "/" + n, "w").write(t)
    r = shot.Run(home=h, port=3600 + k, args=["-local", *a]); time.sleep(2.2); r.read(.3); return r
def say(ok, t): out.append((ok, t)); print("ok   " if ok else "WRONG", t, flush=True)
P = {"a loop": "Do : Loop", "a pause": "Pause 1000000", "INPUT": "Input a$", "sound": "Play Tone 440, 550\nDo : a = Sin(a + 1) : Loop",
     "files": "Do\nOpen \"x\" For Output As #1\nFor i = 1 To 500 : Print #1, i : Next\nClose #1\nLoop", "drawing": "Do\nBox Rnd * 700, Rnd * 500, 90, 90, 1, Rnd * 1e6, Rnd * 1e6\nLoop",
     "an interrupt that never ends": "SetTick 50, t\nDo : Loop\nSub t\nDo : Loop\nEnd Sub", "a network server": "Open \"UDP Server:47311\" As #1\nDo : a$ = Input$(10, #1) : Loop"}
def basic(k, names):
    r = start(k, files={"p%d.bas" % i: P[n] + "\n" for i, n in enumerate(names)})
    for i, n in enumerate(names):
        r.send('RUN "p%d.bas"' % i); time.sleep(.8); r.read(.1); key(r); say(back(r), n)
    r.close()
def often(k):                                   # at any moment, 25 times
    r = start(k, files={"p.bas": P["files"].replace("Loop", "Box 1, 1, 90, 90 : Play Tone 300, 300, 9\nLoop", 1) + "\n"}); n = 0
    for i in range(25):
        r.send('RUN "p.bas"'); time.sleep(.2 + random.random() * .3); key(r); o = ""; end = time.time() + 6
        while time.time() < end and not ("Mather" in o and o.rstrip().endswith(">")): o += r.read(.05)
        n += "Mather" in o
        if "Mather" not in o: break
    say(n == 25 and r.p.poll() is None, "25 resets at any moment: %d" % n); r.close()
def hang(k, how="h"):
    r = start(k, "-testfault", how); time.sleep(2); r.send("Print 6 * 7"); a = "42" in r.read(.6); key(r); b = back(r); say(not a and b, "nothing answers, " + ("the interrupts off" if how == "h" else "in a call of Windows' that never returns")); r.close()
def autorun(k):
    r = start(k, files={"AUTORUN.BAS": 'Print "it runs"\nDo : Loop\n'}); r.send("OPTION AUTORUN ON"); r.read(2); r.send("CPU RESTART"); a = r.read(3); key(r); o = r.read(3)
    say("it runs" in a and "it runs" not in o and o.rstrip().endswith(">"), "OPTION AUTORUN ON: to the prompt"); r.close()
def amiga(k):
    if not os.path.exists(AM + "amiga-os-130.rom"): return print("     the Amiga's files are not here: left out")
    r = start(k, files={"amiga/" + n: AM + n for n in ("amiga.app", "amiga-os-130.rom", "wb.adf")}); r.send('CHDIR "A:/amiga"'); r.read(.4)
    r.send('RUN "amiga.app", "wb.adf"'); r.read(3); shot.press(r.h, 0x7A, up=False); time.sleep(.1); shot.press(r.h, 0x7A, down=False); o = r.read(1); say("disk menu" in o, "F11 in the Amiga app: its disk menu")
    shot.press(r.h, 0x7B, up=False); time.sleep(.1); shot.press(r.h, 0x7B, down=False); o = r.read(1.5); say("frames" in o, "F12 leaves it")
    r.send('RUN "amiga.app", "wb.adf"'); r.read(2.5); key(r); say(back(r), "an app"); r.close()
n = list(P); J = [(basic, 0, n[:4]), (basic, 1, n[4:]), (often, 2), (hang, 3), (hang, 6, "w"), (autorun, 4), (amiga, 5)]
def go(j):
    try: j[0](*j[1:])
    except Exception as x: say(False, "%s: %r" % (j[0].__name__, x))
ts = [threading.Thread(target=go, args=(j,)) for j in J]; [t.start() for t in ts]; [t.join() for t in ts]
bad = sum(not a for a, b in out); print(bad, "wrong"); sys.exit(bool(bad))
