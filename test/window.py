#!/usr/bin/env python3
"""window.py: the window keeps its place, has the program's name, and asks before text in the editor is lost. It stays behind the other windows. About 12 s."""
import ctypes, os, shutil, subprocess, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from ctypes import wintypes as W
import shot
from job import tie
from conport import Con
u = shot.u; HOME = tempfile.mkdtemp(prefix="mmb4w-window"); bad = 0
def check(n, ok, what=""):
    global bad; bad += not ok; print("%-34s %s" % (n, "ok" if ok else "WRONG " + str(what)[-600:]))
def start(*a):
    p = tie(subprocess.Popen([os.path.join(HERE, "..", "MMBasic.exe"), "-port", "2498", "-window", "-background", "-testplace", "-mute", "-local", "-home", HOME] + list(a)))
    h = shot.window(p.pid); c = Con(port=2498); c.read(3); return p, h, c
def rect(h): r = W.RECT(); u.GetWindowRect(h, ctypes.byref(r)); return r.left, r.top, r.right, r.bottom
def title(h): b = ctypes.create_unicode_buffer(200); u.GetWindowTextW(h, b, 200); return b.value
def dialog(pid):
    out = []
    @ctypes.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
    def cb(h, l):
        q = W.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(q)); c = ctypes.create_unicode_buffer(40); u.GetClassNameW(h, c, 40)
        if q.value == pid and c.value == "#32770" and u.IsWindowVisible(h): out.append(h)
        return True
    u.EnumWindows(cb, 0); return out[0] if out else None
ENTER, EXIT, CLOSE, CMD = 0x231, 0x232, 0x10, 0x111; F = 0x14
p, h, c = start(); a = rect(h)
u.SendMessageW(h, ENTER, 0, 0); u.SetWindowPos(h, None, a[0] + 60, a[1] + 40, 0, 0, F | 1); u.SendMessageW(h, EXIT, 0, 0); b = rect(h)
check("moved", b[0] == a[0] + 60, (a, b))
open(os.path.join(HOME, "tune.bas"), "w").write("Print 1\n"); c.cmd('RUN "tune.bas"'); time.sleep(1.3); check("the program's name", title(h) == "tune.bas - MMBasic", title(h))
u.PostMessageW(h, CLOSE, 0, 0); time.sleep(.8); check("closes at once at the prompt", p.poll() == 0, p.poll()); c.close()
if p.poll() is None: p.kill()
p, h, c = start(); d = rect(h); check("the same place", max(abs(x - y) for x, y in zip(b, d)) <= 1, (b, d))
u.SendMessageW(h, ENTER, 0, 0); u.SetWindowPos(h, None, d[0], d[1], 700, 500, F); u.SendMessageW(h, EXIT, 0, 0); e = rect(h)
c.send('EDIT "tune.bas"\r'); time.sleep(.8); c.send("abc"); time.sleep(.5)
u.PostMessageW(h, CLOSE, 0, 0); time.sleep(.8); q = dialog(p.pid); check("asks when text is not saved", q is not None and p.poll() is None)
if q: u.PostMessageW(q, CMD, 2, 0); time.sleep(.5)
check("Cancel: it goes on", p.poll() is None and not dialog(p.pid))
u.PostMessageW(h, CLOSE, 0, 0); time.sleep(.8); q = dialog(p.pid)
if q: u.PostMessageW(q, CMD, 1, 0); time.sleep(.8)
check("OK: it closes", p.poll() == 0, p.poll()); c.close()
if p.poll() is None: p.kill()
p, h, c = start(); g = rect(h); check("the size too", max(abs(x - y) for x, y in zip(e, g)) <= 1, (e, g)); c.close(); p.kill(); p.wait()
shutil.rmtree(HOME, ignore_errors=True); print("%d wrong" % bad); sys.exit(bad > 0)
