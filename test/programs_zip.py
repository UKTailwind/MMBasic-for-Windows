#!/usr/bin/env python3
"""programs_zip.py ZIP [-x EXE] [name,name...]: every app of the programs zip, unpacked as a new user has it, is started as its README says, on MMBasic.exe, muted, eight
at a time. Each has a home folder with its own folder of the zip only, so it also shows a file that the zip lacks. Its picture is %TEMP%/mmb4w/pzip/NAME.png, and what it
printed NAME.txt. About a minute. A crash, an exe that ends and the wrong words count as wrong; the pictures are to be looked at. No ROMs: the emulators that need them must say so."""
import sys, os, re, shutil, threading, queue, time, zipfile
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); sys.path.insert(0, ROOT + "/tools"); sys.dont_write_bytecode = True
import shot
a = sys.argv[1:]; EXE = ROOT + "/MMBasic.exe" if os.name == "nt" else shot.EXE
if "-x" in a: i = a.index("-x"); EXE = a[i + 1]; del a[i:i + 2]
Z = zipfile.ZipFile(a[0]); only = a[1].split(",") if len(a) > 1 else None; T = os.path.join(os.environ["TEMP"], "mmb4w", "pzip"); os.makedirs(T, exist_ok=True)
# what is typed after CHDIR to the folder, and what must be printed ("" for a program with a screen of its own: running at the end is right)
SAY = {"curl": ('RUN "curl.app", --version', r"curl 8\.\d+"), "sql": ('RUN "sql.app", computers.db "SELECT count(*) FROM computer"', r"\n\s*\d+"), "tts": ('RUN "tts.app", "Hello"', None), "printer": ('RUN "printer.app", "-h"', r"-a"),
       "cc": ('CC "examples/shapes.c" : RUN "examples/shapes.bc"', None), "zip": ('RUN "zip.app", t.zip zip.app\rRUN "unzip.app", -v t.zip\rRUN "tar.app", -czf t.tgz unzip.app\rRUN "gzip.app", -t t.tgz\rFILES', r"(?s)zip\.app.*t\.tgz.*t\.zip"),
       "micropython.app": ('RUN "micropython.app"', r">>> "), "nn": ('RUN "nn_xor.bas"', None), "ttf": ('RUN "ttfdemo.bas"', None), "git": ('GIT STATUS', r"(?i)git|repository"), "vt100": ('RUN "vt100.app", COM99', None), "gameboy": ('RUN "gameboy.app"', None), "browser": ('MODE 9,16 : RUN "browser.app"', "")}
for n in ("amiga", "atom", "dragon", "electron", "hexen", "zx81"): SAY[n] = ('RUN "%s.app"' % n, r"(?i)no amiga-os-130\.rom|ROMs? (are|is) not in|it needs the ZX81's ROM|No IWAD was found")       # (what they need)
Q = queue.Queue(); lock = threading.Lock(); bad = []; strip = lambda s: re.sub(r"\x1b\[[0-9;?]*[A-Za-z]|\x1b[()][0-9A-B]|\x1b[=>78]", "", s).replace("\r", "")
def one(k, name):
    home = T + "/h_" + name; shutil.rmtree(home, ignore_errors=True); os.makedirs(home); f = "" if name.endswith(".app") else name + "/"
    for n in Z.namelist():
        if n == name or f and n.startswith(f): Z.extract(n, home)
    apps = [n for n in Z.namelist() if f and n.startswith(f) and n.endswith(".app")]; cmd, want = SAY.get(name, ('RUN "%s"' % (os.path.basename(apps[0]) if apps else name), ""))
    r = shot.Run(exe=EXE, home=home, port=3100 + k, args=["-local"]); time.sleep(.8); r.read(3)
    if f: r.send('CHDIR "A:/%s"' % name); r.read(2)
    o = ""; L = cmd.split("\r")
    for x in L: r.send(x); o += r.read(9 if len(L) == 1 else 1.5)
    shot.shot(r.h, T + "/%s.png" % name); o = strip(o + r.read(.5)); ex = r.p.poll(); r.close(); open(T + "/%s.txt" % name, "w", encoding="utf-8").write(o)
    L = open(r.log, errors="replace").read() if os.path.exists(r.log) else ""; ended = bool(re.search(r"\n> ?$", o)); w = []
    if ex is not None: w.append("the exe ended: %s" % ex)
    if "crash" in o or "fault" in L: w.append("a crash")
    if want and not re.search(want, o): w.append("no %r" % want)
    if want == "" and ended: w.append("ended")
    with lock: print("%-15s %-8s %-6s %s" % (name, "ended" if ended else "running", "WRONG" if w else "ok", "; ".join(w) or " / ".join(x.strip() for x in o.split("\n")[1:] if x.strip() and x.strip() != ">")[:110]), flush=True); bad.extend([name] if w else [])
def work():
    while True:
        try: k, n = Q.get_nowait()
        except queue.Empty: return
        try: one(k, n)
        except Exception as e: print(n, "RUNNER", repr(e), flush=True); bad.append(n)
names = sorted({n.split("/")[0] for n in Z.namelist() if n.endswith((".app", ".mod"))})
for k, n in enumerate(names):
    if not only or n in only: Q.put((k, n))
t = [threading.Thread(target=work) for _ in range(int(os.environ.get("PZJOBS", 8)))]; [x.start() for x in t]; [x.join() for x in t]; print("%d programs, %d wrong: %s" % (len(names) if not only else len(only), len(bad), " ".join(bad)))
sys.exit(bool(bad))
