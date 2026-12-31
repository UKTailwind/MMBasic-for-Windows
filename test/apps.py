#!/usr/bin/env python3
"""apps.py [-v]: loadable programs and modules, tested on this PC. test/svc.c (every service of the CMM2's table), the ways a program ends and
goes wrong, the CMM2's own example programs and USER module, the network against servers here, and what the loader refuses."""
import os, platform, re, shutil, socket, subprocess, sys, threading, time
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); CMM2 = os.path.join(os.path.dirname(ROOT), "CMM2V1.5"); EX = os.path.join(CMM2, "tools", "sdk", "examples")
sys.dont_write_bytecode = True; sys.path.insert(0, os.path.join(ROOT, "tools"))
from conport import Con; from job import EXENAME, WSL, wsl, drive
T = os.path.join(os.environ["TEMP"], "mmb4w", "apptest"); H = os.path.join(T, "home"); shutil.rmtree(T, ignore_errors=True); os.makedirs(H); V = "-v" in sys.argv; PORT = 40111
def build(out, *a):
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "sdk", "build.py"), os.path.join(H, out)] + list(a), capture_output=True, text=True, cwd=ROOT)
    if r.returncode or not os.path.exists(os.path.join(H, out)): return "%s does not build: %s" % (out, (r.stdout + r.stderr)[-500:])
def tcp():
    s = socket.create_server(("127.0.0.1", PORT))
    def one(c):
        while True:
            try: b = c.recv(65536)
            except OSError: return
            if not b: c.close(); return
            c.sendall(b)
    while True: threading.Thread(target=one, args=(s.accept()[0],), daemon=True).start()
def udp():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(("127.0.0.1", PORT))
    while True: b, a = s.recvfrom(2000); s.sendto(b, a)
N = [0, 0]
def main():
    B = [["svc.app", os.path.join(HERE, "svc.c"), "--api", "27", "--stack", "0x10000"], ["hello.app", EX + "/hello.c"], ["tztest.app", EX + "/tztest.c", "--api", "26"],
         ["oplbench.app", EX + "/oplbench.c", EX + "/nuked/opl3.c", "-I", EX + "/nuked", "--api", "5"], ["proforma.mod", EX + "/user/proforma.c", "--user"]]
    t = []; bad = []
    for b in B: t.append(threading.Thread(target=lambda b=b: bad.append(build(*b)))); t[-1].start()
    for x in t: x.join()
    for x in filter(None, bad): print("BAD", x); N[1] += 1
    for f, m in (("arm.app", b"CMM2IMG\0"), ("pico.app", b"PICOIMG\0"), ("text.app", b"Not one\0")): open(os.path.join(H, f), "wb").write(m + bytes(200))
    for f in (tcp, udp): threading.Thread(target=f, daemon=True).start()
    open(os.path.join(H, "run.bas"), "w").write('PRINT "before"\nRUN "hello.app", code\nPRINT "after"\n')
    c = Con(port=2494, exe=os.path.join(ROOT, EXENAME), home=H, args=["-mute", "-local"]); c.read(3)
    def do(line, want, w=15, no=None):
        c.s.sendall(b"\x03" if line == "^C" else (line + "\r").encode()); o = re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", c.read(w)).replace("\r\n", "\n"); ok = all(re.search(x, o) for x in ([want] if isinstance(want, str) else want)) and not (no and re.search(no, o))
        N[not ok] += 1
        if V or not ok: print("ok " if ok else "BAD", line, "" if ok else "(no %r)" % (want,)); print("     " + o.strip()[-1200:].replace("\n", "\n     "))
    do('RUN "svc.app"', r"\d+ right, 0 wrong", 25)
    do('RUN "svc.app", net %d' % PORT, r"\d+ right, 0 wrong", 25)
    ARM = platform.machine() == "aarch64"       # (there an address is always in a register, so what is at 0 and a little above is memory, as on a CMM2; a PC's compiler puts these addresses into the instruction)
    for k, a in (("write", "address &H00001234"), ("null", "address &H00000000"), ("jump", "at &H70000000"), ("stack", "fault &H10000"), ("sound", "address &H00000000")): do('RUN "svc.app", ' + k, {"write": r"\d+ right, 0 wrong", "null": r"\n0\n", "sound": "Restarted after a crash in svc.app"}[k] if ARM and k in ("write", "null", "sound") else ["Restarted after a crash in svc.app", a])
    do('RUN "svc.app", abort', "ended with code 134"); do('RUN "svc.app", error', "Not a command"); do('RUN "svc.app", spin', "", 1); do("^C", "ended with code 3")
    do('RUN "hello.app", one "two three"', [r'argv\[2\] = "two three"', "read back: written by hello.app, pi is 3.141593"]); do('RUN "hello.app", leave', "ended with code 42", no="not reached"); do('RUN "hello.app", code', "ended with code 7")
    do('RUN "tztest.app"', "services 27"); do('RUN "oplbench.app", 1', "in flash: "); do('RUN "arm.app"', "This program is for the CMM2, not MMBasic for (Windows|Linux)"); do('RUN "pico.app"', "for the PicoMite"); do('RUN "text.app"', "Not a loadable program"); do('RUN "none.app"', "ould not find|annot find")
    do('RUN "run.bas"', "before"); do('USER LOAD "hello.app"', "Not a module"); do('USER LOAD "proforma.mod"', "^[^A-Z]*USER LOAD \"proforma.mod\"\n>"); do('USER HELLO "Peter"', "Hello, Peter")
    do('PRINT USER(ADD 2, 3.5), USER(REVERSE$ "abc"), USER(FIXED$ PI, 3)', r"5\.5\tcba\t3\.142"); do('DIM a(9)=(1,2,3,4,5,6,7,8,9,10) : USER TOTAL a(), t : PRINT t', "55"); do("USER FROG", "Unknown USER command"); do('RUN "hello.app"', "pi is"); do("USER HELLO", "Hello, world"); do("USER CLOSE", ""); do("USER HELLO", "USER LOAD first")
    do("PRINT 6*7", "42"); c.p.kill()
    print("%d right, %d wrong" % tuple(N)); return bool(N[1])
if __name__ == "__main__": sys.exit(main())
