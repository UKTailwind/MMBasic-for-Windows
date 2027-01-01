#!/usr/bin/env python3
"""The CMM2's programs with their expected output (CMM2V1.5/tests, run by its tools/goldens.py as it stands) on MMBasic.exe.

    gold.py [folder] [-j N] [--only a,b] [--skip a,b] [--pre "OPTION PICOMITE HDMI"] [--map] [--exe file] [--args "-testg2 x"] [--diff N]

folder: cmm2 (the default), picomite, threads, loopback, or a full path. N copies of the exe share the programs, each with
a home folder (the tests in A:/g) and a console port of its own. Outputs and differences: %TEMP%/mmb4w/gold/<folder>."""
import os, re, subprocess, sys, time, shutil, types, json, queue, threading
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
CMM2 = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/") + "/CMM2V1.5"; TMP = os.path.join(os.environ.get("TEMP", "/tmp"), "mmb4w")
sys.path.insert(0, os.path.join(ROOT, "tools")); from job import tie, EXENAME
a = sys.argv[1:]
def opt(n, d=None): return a[a.index(n) + 1] if n in a else d
folder = a[0] if a and not a[0].startswith("-") else "cmm2"
corpus = folder if os.path.isabs(folder) else CMM2 + "/tests/" + folder
EXE = opt("--exe", os.path.join(ROOT, EXENAME)); PRE = opt("--pre"); BASE = int(opt("--port", "2600")) + (0 if os.name == "nt" else 1000)
import serial
sys.modules["zmodem_pc"] = types.ModuleType("zmodem_pc")
sys.path.insert(0, CMM2 + "/tools")
import goldens as G
G.CAP = float(opt("--cap", "20"))
OUT = os.path.join(TMP, "gold", os.path.basename(folder.rstrip("/\\"))); os.makedirs(OUT, exist_ok=True)

class Win(G.Board):
    """One copy of the exe, started again if a program ends it."""
    def __init__(b, k):
        b.k = k; b.baud = 0; b.home = os.path.join(TMP, "gh%d" % (BASE + k)); b.log = os.path.join(TMP, "gh%d.log" % (BASE + k)); b.p = None
        shutil.rmtree(b.home, ignore_errors=True); g = os.path.join(b.home, "g"); os.makedirs(g)
        for f in os.listdir(corpus):
            s = os.path.join(corpus, f)
            if not os.path.isfile(s): continue
            data = open(s, "rb").read()
            if "--map" in a and f.lower().endswith(".bas"): data = G.modemap(data.decode("latin-1")).encode("latin-1")
            open(os.path.join(g, f), "wb").write(data)
        if os.path.exists(b.log): os.remove(b.log)
        b.start()
    def start(b):
        port = BASE + b.k
        b.p = tie(subprocess.Popen([EXE, "-mute", "-port", str(port), "-console", "-home", b.home, "-log", b.log] + opt("--args", "").split(), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, **({"creationflags": 0x08000000} if os.name == "nt" else {})))
        end = time.time() + 6
        while True:
            try: b.s = serial.serial_for_url("socket://127.0.0.1:%d" % port, timeout=0.02); break
            except serial.SerialException:
                if time.time() > end or b.p.poll() is not None: raise
                time.sleep(.05)
        b.attention()
        if PRE: b.send_line(PRE); time.sleep(1.5); b.attention()
        b.cmd('CHDIR "A:/g"')
    def _read(b):
        try: t = b.s.read(4096)
        except Exception: t = b""; time.sleep(.02)
        return t.decode("latin-1")
    def attention(b):
        b.s.write(b"\x03"); time.sleep(.05); b.s.write(b"\x03"); time.sleep(.05); b.drain(.1); b.s.write(b"\r")
        return b.wait_prompt(5)
    def alive(b):
        try:
            if b.p.poll() is None: b.attention(); return True
        except Exception: pass
        b.p.kill(); b.p.wait(); b.start(); return False

def one(b, n):
    inputs = G.read_inputs(corpus, n); prog = n + ".bas"
    f = G.foreign_code(corpus, prog)
    if f: return {"name": n, "class": "SKIPPED", "note": "PicoMite CSUB code in " + f}
    o = []; s = []; t = 0
    for i in range(2):
        b.attention(); b.cmd('CHDIR "A:/g"'); b.cmd("RAM ERASE ALL")
        if re.search(r"\bFLASH\b", open(os.path.join(corpus, prog), encoding="latin-1").read(), re.I): b.cmd("FLASH ERASE ALL", 20)
        si, oi, ti = G.run_program(b, 'RUN "%s"' % prog, inputs); t = t or ti
        open(os.path.join(OUT, n + (".out2" if i else ".out")), "w", encoding="utf-8").write(oi)
        if not b.alive():
            si = "HUNG"; oi += "\n[the exe hung or ended]\n"
            m = re.findall(r"fault .*\n.*\n.*", open(b.log, errors="replace").read()); oi += m[-1][:900] if m else ""
        s.append(si); o.append(oi)
        if si == "HUNG": break
    if len(o) == 1: return {"name": n, "class": "HUNG", "secs": t, "note": o[0][-300:]}
    r = G.score(n, s[0], o[0], o[1], t, inputs, corpus, OUT)
    e = os.path.join(corpus, n + ".expected")   # one that is meant to end in an error
    if s[0] == "ERROR" and os.path.exists(e) and G.norm(o[0], inputs) == G.norm(open(e, encoding="latin-1").read()): r["class"] = "MATCH"
    if s[1] == "HUNG": r["class"] = "HUNG"; r["note"] = o[1][-300:]
    return r

def show(r):
    if r["class"] == "MATCH" and r["deterministic"]: return
    with LOCK:
        print("%-12s %-11s %s%s" % (r["name"], r["class"], "" if r.get("deterministic", True) else "(two runs differ) ", r.get("note", "").replace("\n", " | ")[:300]))
        d = os.path.join(OUT, r["name"] + ".diff")
        if r["class"] == "DIFF" and os.path.exists(d): print("\n".join("      " + l[:150] for l in open(d, encoding="utf-8").read().splitlines()[2:] if l[:1] in "+-@")[:150 * int(opt("--diff", "6"))])
        sys.stdout.flush()

LOCK = threading.Lock()
if __name__ == "__main__":
    names = opt("--only"); names = names.split(",") if names else sorted(f[:-4] for f in os.listdir(corpus) if f.lower().endswith(".bas"))
    skip = set(opt("--skip", "").split(",")); q = queue.Queue(); rows = []; t0 = time.time()
    for n in names:
        if n not in skip: q.put(n)
    def work(k):
        try: b = Win(k)
        except Exception as e: print("copy", k, "did not start:", e); return
        while True:
            try: n = q.get_nowait()
            except queue.Empty: break
            try: rows.append(dict(one(b, n), copy=k)); show(rows[-1])
            except Exception as e:
                rows.append({"name": n, "class": "STOPPED", "note": "%s %s" % (type(e).__name__, str(e)[-200:])})
                show(rows[-1])
                try: b.alive()
                except Exception as e2: print("copy", k, "stopped:", e2); break
        b.p.kill()
    T = [threading.Thread(target=work, args=(k,)) for k in range(min(int(opt("-j", "8")), len(names)))]
    [t.start() for t in T]; [t.join() for t in T]
    rows.sort(key=lambda r: r["name"]); json.dump(rows, open(os.path.join(OUT, "summary.json"), "w"), indent=1)
    c = {}
    for r in rows: c[r["class"]] = c.get(r["class"], 0) + 1
    print(folder, c, "%.0f s" % (time.time() - t0))
