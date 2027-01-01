#!/usr/bin/env python3
"""The MMBasic conformance suite (PicoMite/mmbasic-conformance/mmct.py, as it stands) on MMBasic.exe.

    ct.py [-j N] [--tier core,cap] [--only a,b] [--skip a,b] [--exe file] [--args "-local"] [--pre "OPTION TFTP ON"] [-v]

N copies of the exe run at once, each with a home folder and a console port of its own, and share the modules. The files
go straight into the home folder. Results: test/results."""
import os, re, subprocess, sys, time, shutil
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
SUITE = "D:/Dropbox/PicoMite/mmbasic-conformance"         # (the suite itself: a copy beside a copy of this project was once two days old, and nothing said so)
if os.environ.get("MMCT"): SUITE = os.environ["MMCT"]
if not os.path.isdir(SUITE): SUITE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))).replace("\\", "/") + "/PicoMite/mmbasic-conformance"
TMP = os.path.join(os.environ.get("TEMP", "/tmp"), "mmb4w")
sys.path.insert(0, os.path.join(ROOT, "tools")); from job import tie, EXENAME
a = sys.argv[1:]
def opt(n, d=None): return a[a.index(n) + 1] if n in a else d
for i, x in enumerate(a):                       # (a tier named without --tier was passed over once, and only "core" was run)
    if not x.startswith("-") and not (i and a[i - 1].startswith("-") and a[i - 1] != "-v"): sys.exit("ct.py: what is %r? Tiers go after --tier, modules after --only" % x)
EXE = opt("--exe", os.path.join(ROOT, EXENAME)); APPS = os.path.join(ROOT, "apps" if os.name == "nt" else "apps-linux/" + os.uname().machine)

def shard(k, only, tiers):
    sys.path.insert(0, SUITE)
    import serial, mmct
    port = (2500 if os.name == "nt" else 3500) + k; home = os.path.join(TMP, "ct%d" % k)
    shutil.rmtree(home, ignore_errors=True); os.makedirs(home)
    if "nn" in only: sys.path.insert(0, HERE); nn = os.path.join(home, "nn"); made = os.path.join(HERE, "native-linux", "nn"); (shutil.copytree(made, nn) if os.path.isdir(made) else __import__("nnfiles").main(nn))
    log = os.path.join(TMP, "ct%d.log" % k)
    if os.path.exists(log): os.remove(log)
    p = tie(subprocess.Popen([EXE, "-mute", "-port", str(port), "-console", "-home", home, "-log", log] + opt("--args", "").split(), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
    def Serial(port_, baud=0, **kw):
        end = time.time() + 5
        while True:
            try: return serial.serial_for_url("socket://127.0.0.1:%d" % port, **kw)
            except serial.SerialException:
                if time.time() > end or p.poll() is not None: raise
                time.sleep(.05)
    if os.name != "nt":                                 # (Windows' folders, seen from WSL)
        r = mmct.SUITE["roots"]
        for k_, v in r.items(): r[k_] = re.sub(r"^([A-Za-z]):", lambda m: os.environ.get("MMB_D") or "/mnt/" + m[1].lower(), v)
    class S: pass
    fake = S()
    for n in ("SerialException", "SerialTimeoutException", "serial_for_url"): setattr(fake, n, getattr(serial, n))
    if opt("--pre"):                                    # options, before the suite has the console
        c = Serial(0, timeout=.2); t = b""
        while not t.endswith(b"> "): t += c.read(500)
        c.write((opt("--pre") + "\r").encode()); time.sleep(1.5); c.read(5000); c.close()
    fake.Serial = Serial; mmct.serial = fake; mmct.CHAR_GAP = 0; mmct.LINE_GAP = 0.005
    def send(b, st, devname, text, binary=None):
        data = binary if binary is not None else text.replace("\n", "\r\n").encode("latin-1")
        if data[:8] in (b"CMM2IMG\0", b"XMM2IMG\0"):           # a program or module: the same, built for Windows
            w = [f for d in [os.path.join(HERE, "native" if os.name == "nt" else "native-linux")] + [os.path.join(APPS, x) for x in os.listdir(APPS)] for f in [os.path.join(d, os.path.basename(devname))] if os.path.exists(f)]
            if w: data = open(w[0], "rb").read()
        path = (devname if ":" in devname else "%s/%s" % (st["dir"], devname)).split(":")[1].lstrip("/")
        os.makedirs(os.path.dirname(os.path.join(home, path)), exist_ok=True)
        open(os.path.join(home, path), "wb").write(data); return len(data)
    mmct.send = send
    def restart(self, wait=45):
        self.drain(.05); self.send_line("CPU RESTART"); time.sleep(.3); self.wait_boot(10)
        return self.attention()
    mmct.Board.restart = restart
    st = os.path.join(TMP, "win%d" % k)
    shutil.copy(os.path.join(HERE, "win.toml"), st + ".toml")
    try: rc = mmct.run(st, only=only, tiers=tiers)
    except BaseException as e: print("STOPPED", type(e).__name__, e); rc = 2
    if p.poll() is not None: print("THE EXE ENDED, code", p.returncode)
    else: p.kill()
    t = open(log, errors="replace").read() if os.path.exists(log) else ""
    for m in re.findall(r"fault .*\n.*\n.*", t)[:3]: print(m[:900])
    return rc if isinstance(rc, int) else 0

if __name__ == "__main__":
    if "--shard" in a: sys.exit(shard(int(opt("--shard")), opt("--only", "").split(","), tuple(opt("--tier").split(","))))
    tiers = opt("--tier", "core").split(","); skip = set(opt("--skip", "").split(","))
    names = opt("--only"); names = names.split(",") if names else sorted(f[:-4] for t in tiers for f in os.listdir(os.path.join(SUITE, t)) if f.endswith(".bas"))
    names = [n for n in names if n not in skip]
    n = min(int(opt("-j", "6")), len(names)); t0 = time.time()
    ps = []
    for k in range(n):
        f = open(os.path.join(TMP, "shard%d.txt" % k), "w+b") if os.path.isdir(TMP) else (os.makedirs(TMP) or open(os.path.join(TMP, "shard%d.txt" % k), "w+b"))
        ps.append((subprocess.Popen([sys.executable, __file__, "--shard", str(k), "--only", ",".join(names[k::n]), "--tier", ",".join(tiers), "--exe", EXE] + [x for n in ("--args", "--pre") if n in a for x in (n, opt(n))], stdout=f, stderr=subprocess.STDOUT), f, names[k::n]))
    bad = 0
    for p, f, ns in ps:
        p.wait(); f.seek(0); t = f.read().decode("utf-8", "replace"); bad |= p.returncode
        print(t if "-v" in a else "\n".join(l for l in t.splitlines() if re.search(r"\b(ok|FAIL|TIMEOUT|HUNG|STOPPED|ENDED|fault|calls|error|Error|KERNEL|skip|not run|fixed)\b", l)))
        if " modules, " not in t: bad = 1; print("A PART OF THE SUITE DID NOT RUN (%s): %s" % (" ".join(ns), " | ".join(t.strip().splitlines()[-1:])))
    print("%.0f s" % (time.time() - t0)); sys.exit(1 if bad else 0)
