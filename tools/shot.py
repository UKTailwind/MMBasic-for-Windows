#!/usr/bin/env python3
"""Runs MMBasic.exe with its window behind the others, types at it, and saves pictures of the window.
    shot.py [-x exe] [-w wait] [-o out.png] [-k] line ...     lines go over the console port; ~keys go to the window as key presses
"~text" types text with WM_KEYDOWN and WM_KEYUP; "~{F4}" and the like are single keys; "@name" saves name.png then; "%2.5" waits."""
import atexit, ctypes, os, subprocess, sys, time, socket
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from job import tie
from ctypes import wintypes as W
from PIL import Image
T = os.path.join(os.environ["TEMP"], "mmb4w"); HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
u, g = ctypes.windll.user32, ctypes.windll.gdi32
ctypes.windll.shcore.SetProcessDpiAwareness(2)
for f in ("GetWindowDC", "GetDC"): getattr(u, f).restype = ctypes.c_void_p
g.CreateCompatibleDC.restype = g.CreateCompatibleBitmap.restype = g.SelectObject.restype = ctypes.c_void_p
g.CreateCompatibleDC.argtypes = [ctypes.c_void_p]; g.CreateCompatibleBitmap.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
g.SelectObject.argtypes = [ctypes.c_void_p, ctypes.c_void_p]; u.PrintWindow.argtypes = [W.HWND, ctypes.c_void_p, W.UINT]
g.GetDIBits.argtypes = [ctypes.c_void_p, ctypes.c_void_p, W.UINT, W.UINT, ctypes.c_void_p, ctypes.c_void_p, W.UINT]
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]; u.SendMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
VK = {"F%d" % i: 0x6F + i for i in range(1, 13)} | {"ENTER": 13, "ESC": 27, "UP": 0x26, "DOWN": 0x28, "LEFT": 0x25, "RIGHT": 0x27, "HOME": 0x24, "END": 0x23, "DEL": 0x2E, "BS": 8, "TAB": 9, "PGUP": 0x21, "PGDN": 0x22, "INS": 0x2D}
EXT = {0x26, 0x28, 0x25, 0x27, 0x24, 0x23, 0x2E, 0x21, 0x22, 0x2D}
def window(pid, wait=6):
    end = time.time() + wait; out = []
    @ctypes.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
    def cb(h, l):
        p = W.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(p)); c = ctypes.create_unicode_buffer(40); u.GetClassNameW(h, c, 40)
        if p.value == pid and c.value == "MMBasic": out.append(h)
        return True
    while time.time() < end and not out: u.EnumWindows(cb, 0); time.sleep(.05)
    return out[0] if out else None
def shot(h, name):
    r = W.RECT(); u.GetClientRect(h, ctypes.byref(r)); w, ht = r.right, r.bottom
    dc = u.GetDC(None); m = g.CreateCompatibleDC(dc); b = g.CreateCompatibleBitmap(dc, w, ht); g.SelectObject(m, b)
    u.PrintWindow(h, m, 3)
    class H(ctypes.Structure): _fields_ = [("a", W.DWORD), ("w", W.LONG), ("h", W.LONG), ("p", W.WORD), ("b", W.WORD), ("c", W.DWORD), ("s", W.DWORD), ("x", W.LONG), ("y", W.LONG), ("u", W.DWORD), ("i", W.DWORD)]
    i = H(40, w, -ht, 1, 32, 0, 0, 0, 0, 0, 0); buf = ctypes.create_string_buffer(w * ht * 4)
    g.GetDIBits(m, b, 0, ht, buf, ctypes.byref(i), 0)
    im = Image.frombuffer("RGB", (w, ht), buf.raw, "raw", "BGRX", 0, 1); im.save(name); return im
def press(h, vk, up=True, down=True):
    s = u.MapVirtualKeyW(vk, 0); l = 1 | s << 16 | (1 << 24 if vk in EXT else 0)
    if down: u.PostMessageW(h, 0x100, vk, l)
    if up: time.sleep(.03); u.PostMessageW(h, 0x101, vk, l | 0xC0000000)
def typed(h, t):
    i = 0
    while i < len(t):
        if t[i] == "{":
            j = t.index("}", i); press(h, VK[t[i + 1:j]]); i = j + 1
        else:
            v = u.VkKeyScanW(ord(t[i])); sh = v >> 8 & 1
            if sh: press(h, 0x10, up=False); time.sleep(.01)
            press(h, v & 255)
            if sh: press(h, 0x10, down=False)
            i += 1
        time.sleep(.03)
class Run:
    def __init__(s, exe=None, home=None, port=2431, args=()):
        home = home or os.path.join(T, "winhome"); os.makedirs(home, exist_ok=True); s.log = os.path.join(T, "win.log" if port == 2431 else "win%d.log" % port)
        if os.path.exists(s.log): os.remove(s.log)
        s.p = tie(subprocess.Popen([exe or os.path.join(HERE, "MMBasic.exe"), "-background", "-mute", "-port", str(port), "-home", home, "-log", s.log, *args]))
        atexit.register(s.p.kill)
        s.h = window(s.p.pid); end = time.time() + 5
        while True:
            try: s.s = socket.create_connection(("127.0.0.1", port), 1); break
            except OSError:
                if time.time() > end: raise
                time.sleep(.05)
        s.s.settimeout(.05)
    def send(s, t): s.s.sendall((t + "\r").encode("latin-1"))
    def read(s, t=.3):
        o = b""; end = time.time() + t
        while time.time() < end:
            try: o += s.s.recv(65536)
            except OSError: pass
        return o.decode("latin-1")
    def close(s): s.p.kill()
if __name__ == "__main__":
    a = sys.argv[1:]; opt = {}
    while a and a[0] in ("-x", "-w", "-o"): opt[a[0]] = a[1]; a = a[2:]
    r = Run(opt.get("-x")); time.sleep(1.0); print(r.read(.2).replace("\x1b", "^["))
    try:
        for l in a:
            if l[0] == "~": typed(r.h, l[1:])
            elif l[0] == "@": shot(r.h, os.path.join(T, l[1:] + ".png"))
            elif l[0] == "%": time.sleep(float(l[1:]))
            else: r.send(l); print(r.read(float(opt.get("-w", .5))).replace("\x1b", "^["))
        im = shot(r.h, opt.get("-o") or os.path.join(T, "shot.png")); print(im.size, "exit", r.p.poll())
    finally: r.close()
