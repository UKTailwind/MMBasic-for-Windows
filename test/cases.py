#!/usr/bin/env python3
"""cases.py [-x exe] [-p port] [-v] [part ...]: the CMM2 session's own checks of its corrections (CMM2V1.5/build/rc9_cases, as they stand) on MMBasic.exe.

A part is core gfx dev thr (lists of programs, by rc.py), cont rev xm (scripts), or net:opt net:web ... (t_net.py's parts). Each has a copy of the exe, a home
folder and a console port of its own, all at once (net:tftp and net:client one after the other, for port 69): about a minute. The scripts talk to a serial port and
send files by TFTP: here the port is the exe's console port and a file is written into the home folder. What needs a board's pins or DAC is counted apart."""
import os, re, shutil, subprocess, sys, time, types
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); sys.path.insert(0, os.path.join(ROOT, "tools")); from job import tie, EXENAME, WSL, wsl, drive
CMM2 = os.path.join(os.path.dirname(ROOT), "CMM2V1.5"); 
if not os.path.isdir(CMM2 + "/build/rc9_cases"): CMM2 = drive("D:/Dropbox/VSCode-STM32/CMM2V1.5")       # (a copy of this project elsewhere; the scripts name this folder too)
CASES = os.path.join(CMM2, "build", "rc9_cases"); TMP = os.path.join(os.environ["TEMP"], "mmb4w")
a = sys.argv[1:]
def opt(n, d):
    if n not in a: return d
    i = a.index(n); v = a[i + 1]; del a[i:i + 2]; return v
EXE = opt("-x", os.path.join(ROOT, EXENAME)); PORT = int(opt("-p", "2700" if os.name == "nt" else "3700")); one = opt("--one", None)
SETS = ["core", "gfx", "dev", "thr", "cont", "rev", "xm"]; NET = ["net:" + x for x in ("opt", "net", "net2", "tel", "tftp", "web", "leave", "client")]

if one:
    import serial
    home = os.path.join(TMP, "case%d" % PORT); shutil.rmtree(home, ignore_errors=True); os.makedirs(home); log = home + ".log"
    if os.path.exists(log): os.remove(log)
    tts = os.path.join(os.path.expanduser("~"), "Documents", "MMBasic", "tts")
    for t in (tts, drive("D:/Users/peter/Documents/MMBasic/tts")):
        if one == "dev" and os.path.isdir(t): shutil.copytree(t, home + "/tts"); break
    p = tie(subprocess.Popen([EXE, "-mute", "-local", "-port", str(PORT), "-console", "-home", home, "-log", log], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
    def port(name, baud, timeout=.05):
        end = time.time() + 6
        while True:
            try: s = serial.serial_for_url("socket://127.0.0.1:%d" % PORT, timeout=timeout); break
            except serial.SerialException:
                if time.time() > end: raise
                time.sleep(.05)
        class Port(type(s)): in_waiting = property(lambda s: 65536)      # (the library only says 0 or 1 for a socket)
        s.__class__ = Port; time.sleep(.5); return s
    serial.Serial = port
    peer = types.ModuleType("peer")
    def put(ip, n, d, *x): open(os.path.join(home, n.split(":")[-1].lstrip("/")), "wb").write(d)
    peer.tftp_put = put; sys.modules["peer"] = peer
    want = {"gfx": "OPTION MAXCTRLS 10", "net:tftp": "OPTION TFTP ON", "net:web": "OPTION TCP SERVER PORT 8111", "net:leave": "OPTION TCP SERVER PORT 8112"}.get(one)
    sys.path.insert(0, os.path.join(CMM2, "build", "rc8_deferred", "zx")); from con import Con
    end = time.time() + 15
    while not (os.path.exists(log) and "reset" in open(log, errors="replace").read()) and time.time() < end: time.sleep(.05)       # (a new home folder: MMBasic starts twice)
    while want:                                                   # an option some of the cases need; it restarts MMBasic
        k = Con("x"); r = k.cmd("OPTION LIST", 6); ok = want in r
        if not ok: k.p.write((want + "\r").encode()); time.sleep(.8)
        k.p.close(); time.sleep(.2)
        if ok: break
        if time.time() > end: print("WRONG: %s did not come" % want, repr(r)[-200:]); break
    f = {"core": "rc", "gfx": "rc", "dev": "rc", "thr": "rc"}.get(one, "t_net" if one.startswith("net:") else "t_" + one)
    sys.argv = [f] + (["WIN", "127.0.0.1", CASES + "/t_%s.py" % one, "off"] if f == "rc" else ["WIN", "127.0.0.1", one[4:]] if f == "t_net" else ["WIN"] if one == "xm" else ["WIN", "127.0.0.1", "off"])
    try: exec(compile(open(os.path.join(CASES, f + ".py"), encoding="utf-8").read().replace("pack('hh'", "pack('hh'" if os.name == "nt" else "pack('ii'"), f, "exec"), {"__name__": "__main__", "__file__": f})
    except SystemExit as e: print("ended:", e)
    except Exception as e: import traceback; print("WRONG: the script itself stopped"); traceback.print_exc(file=sys.stdout)
    L = open(log, errors="replace").read()
    if p.poll() is not None: print("WRONG: the exe ended,", p.poll())
    if "fault" in L: print("WRONG: a fault in the log:", L[L.index("fault") - 200:][:900])
    p.kill(); p.wait(); sys.stdout.flush(); os._exit(0)

v = "-v" in a; a = [x for x in a if x != "-v"] or SETS + NET; bad = 0
def go(x, n): return subprocess.Popen([sys.executable, os.path.abspath(__file__), "-x", EXE, "-p", str(PORT + n), "--one", x], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
def show(x, t, o, secs):
    global bad
    B = r"^WRONG (.*(?:\n +wanted:.*\n +got .*)?Not available on (?:Windows|Linux).*)$"; board = len(re.findall(B, o, re.M)); o = re.sub(B, "a board's: \\1", o, flags=re.M)
    if not re.search(r"\d+ run|\bok\b|\bright\b", o): o += "\nWRONG: it says nothing of a check"
    w = len(re.findall(r"^.*\bWRONG\b", o, re.M)); bad += w; print("==== %-10s %d wrong%s, %.0f s" % (x, w, ", %d need a board's pins or DAC" % board if board else "", secs)); print("\n".join("   " + l[:700] for l in o.split("\n") if l.strip() and (v or w or "wrong" in l)), flush=True)
import threading
lock = threading.Lock()
def chain(xs, n):
    for x in xs:
        t = time.time(); q = tie(go(x, n))
        try: o = q.communicate(timeout=90)[0]
        except subprocess.TimeoutExpired: q.kill(); o = q.communicate()[0] + "\nWRONG: not finished in 90 s"
        with lock: show(x, t, o, time.time() - t)
two = ("net:tftp", "net:client"); G = [[x] for x in a if x not in two] + [[x for x in a if x in two]]
T = [threading.Thread(target=chain, args=(x, i)) for i, x in enumerate(G) if x]
for t in T: t.start()
for t in T: t.join()
print("%d wrong in all" % bad); sys.exit(1 if bad else 0)
