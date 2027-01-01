#!/usr/bin/env python3
"""Talks to a running MMBasic.exe's console port, or starts one: conport.py [-x exe] [-p port] [-h home] [-t secs] line line ...
Each line is typed and the answer read until the prompt comes back."""
import socket, subprocess, sys, time, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from job import tie
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
class Con:
    def __init__(s, port=2424, exe=None, home=None, args=()):
        s.p = None
        if exe:
            if os.name != "nt": port += 1000           # (Windows opens WSL's ports too: the same test on both at once would meet itself)
            s.p = tie(subprocess.Popen([exe, "-port", str(port), "-console", "-home", home, "-log", os.path.join(home, "..", "mmbasic.log")] + list(args),
                                   stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE))
        end = time.time() + 5
        while True:
            try: s.s = socket.create_connection(("127.0.0.1", port), 1); break
            except OSError:
                if time.time() > end: raise
                time.sleep(.05)
        s.port = port; s.s.settimeout(.05)
    def read(s, t=5, until=b"> "):
        b = b""; end = time.time() + t
        while time.time() < end:
            try:
                d = s.s.recv(65536)
                if not d: break
                b += d
            except socket.timeout:
                if until and b.endswith(until): break
            except OSError: b += b"[closed]"; break
        return b.decode("latin-1")
    def send(s, x): s.s.sendall(x.encode("latin-1"))
    def cmd(s, line, t=5): s.send(line + "\r"); return s.read(t)
    def close(s):
        try: s.s.close()
        except OSError: pass
        if s.p:
            if s.p.poll() is None: s.p.kill()
            return s.p.communicate()[1].decode("latin-1")
if __name__ == "__main__":
    a = sys.argv[1:]; exe = os.path.join(ROOT, "MMBasic.exe"); port = 2424; home = os.path.join(os.environ["TEMP"], "mmb4w", "home"); t = 5
    while a and a[0] in ("-x", "-p", "-h", "-t"):
        o, v = a[0], a[1]; a = a[2:]
        if o == "-x": exe = v
        elif o == "-p": port = int(v)
        elif o == "-h": home = v
        else: t = float(v)
    os.makedirs(home, exist_ok=True)
    c = Con(port, exe, home)
    print(c.read(t))
    for l in a: print(c.cmd(l, t))
    r = c.close()
    if r: print("stderr:", r)
