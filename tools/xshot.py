"""A hidden screen for the Linux program's window: Xvfb, xdotool's keys and mouse, and pictures of it. As tools/shot.py on Windows.
    xshot.py [-s 1920x1080] [-a "-software ..."] [-o out.png] line ...    lines go over the console port; "~key" to xdotool (~ctrl+shift+c), "~'text" typed, "@name" a picture then, "%2.5" waits"""
import os, random, re, shutil, struct, subprocess, sys, tempfile, time, zlib, threading
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
try: import numpy as np
except ImportError: np = None                 # (on a real desktop the pictures do without it)
from conport import Con; from job import tie
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); T = os.path.join(os.environ.get("TEMP", "/tmp"), "mmb4w"); os.makedirs(T, exist_ok=True)
EXE = os.environ.get("MMEXE") or next((p for p in (ROOT + "/mmbasic", os.path.expanduser("~/mmb4l-build/mmbasic")) if os.path.exists(p)), ROOT + "/mmbasic")
class Desk:
    """one hidden screen"""
    one = threading.Lock(); num = random.randrange(100, 9000)
    def __init__(s, size="1920x1080"):
        s.real = os.environ.get("XSHOT_DISPLAY")        # a real desktop, one's own (":0"), in place of a hidden screen: pictures by ImageMagick then
        if s.real: s.d = s.real; s.env = dict(os.environ, DISPLAY=s.d); return
        for i in range(20):                     # (its whole line is read: it ends if the pipe is closed between the number and the line's end)
            with Desk.one: Desk.num += 1; k = Desk.num
            s.dir = tempfile.mkdtemp(prefix="xv", dir=T); r, w = os.pipe()
            s.p = tie(subprocess.Popen(["Xvfb", ":%d" % k, "-displayfd", str(w), "-screen", "0", size + "x24", "-fbdir", s.dir, "-nolisten", "tcp", "+extension", "XTEST"], pass_fds=[w], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
            os.close(w); n = open(r, closefd=False).readline().strip(); s.d = ":" + n; os.close(r); s.env = {k: v for k, v in os.environ.items() if k not in ("WAYLAND_DISPLAY", "PULSE_SERVER", "XDG_RUNTIME_DIR")} | {"DISPLAY": s.d, "SDL_VIDEODRIVER": "x11", "SDL_AUDIODRIVER": os.environ.get("SDL_AUDIODRIVER", "dummy")}
            if n: break
            s.p.wait(); shutil.rmtree(s.dir, ignore_errors=True)
        if not n: raise RuntimeError("no hidden screen")
    def do(s, *a):
        try: return subprocess.run(["xdotool"] + [str(x) for x in a], env=s.env, capture_output=True, text=True, timeout=6).stdout
        except subprocess.TimeoutExpired: print("     (xdotool %s: no end)" % " ".join(map(str, a))); return ""
    def grab(s):
        if s.real:
            b = subprocess.run(["import", "-window", "root", "-depth", "8", "ppm:-"], env=s.env, capture_output=True).stdout; h = b.split(b"\n", 3); w, n = map(int, h[1].split())
            return np.frombuffer(h[3], np.uint8, w * n * 3).reshape(n, w, 3)
        b = open(s.dir + "/Xvfb_screen0", "rb").read(); h = struct.unpack(">25I", b[:100]); at = h[0] + h[19] * 12
        return np.frombuffer(b, np.uint8, h[12] * h[5], at).reshape(h[5], h[12])[:, :h[4] * 4].reshape(h[5], h[4], 4)[:, :, 2::-1]
    def close(s):
        if s.real: return
        s.p.terminate(); s.p.wait(); shutil.rmtree(s.dir, ignore_errors=True)
def png(a, name):
    h, w = a.shape[:2]; raw = np.concatenate([np.zeros((h, 1), np.uint8), a.reshape(h, w * 3)], 1).tobytes(); ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    open(name, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw, 1)) + ch(b"IEND", b""))
class Run:
    def __init__(s, desk=None, home=None, port=2440, args=(), exe=None, size="1920x1080", mute=True):
        s.own = desk is None; s.k = desk or Desk(size); s.home = home or tempfile.mkdtemp(prefix="home", dir=T); s.log = os.path.join(s.home, "..", "mmbasic%d.log" % port)
        if os.path.exists(s.log): os.remove(s.log)
        s.p = tie(subprocess.Popen([exe or EXE, "-port", str(port), "-window", "-home", s.home, "-log", s.log] + (["-mute"] if mute else []) + list(args), env=s.k.env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE))
        s.c = Con(port=port); s.w = ""
        for i in range(100):
            s.w = (s.k.do("search", "--onlyvisible", "--pid", s.p.pid) if s.k.real else s.k.do("search", "--onlyvisible", "--class", "MMBasic")).split("\n")[0]
            if s.w: break
            time.sleep(.05)
        s.k.do("windowfocus", "--sync", s.w)
    def read(s, t=5, until=b"> "): return s.c.read(t, until)
    def send(s, x): s.c.send(x + "\r")
    def cmd(s, x, t=5): s.send(x); return s.read(t)
    def place(s): g = dict(l.split("=") for l in s.k.do("getwindowgeometry", "--shell", s.w).split() if "=" in l); return [int(g[k]) for k in ("X", "Y", "WIDTH", "HEIGHT")]
    def grab(s): x, y, w, h = s.place(); return s.k.grab()[max(y, 0):y + h, max(x, 0):x + w]
    def shot(s, name):
        name = name if "/" in name else T + "/" + name
        if s.k.real:                            # (import asks for a click, the whole screen held, if the window is not there)
            if s.p.poll() is None and s.w and s.k.do("getwindowname", s.w): subprocess.run(["timeout", "4", "import", "-window", s.w, name], env=s.k.env)
        else: png(s.grab(), name)
    def key(s, *k): s.k.do("key", *k)
    def text(s, t): s.k.do("type", "--delay", "15", t)
    def logged(s): return open(s.log, errors="replace").read()
    def close(s):
        try: s.c.s.close()
        except OSError: pass
        if s.p.poll() is None: s.p.kill()
        e = s.p.communicate()[1].decode("utf-8", "replace")
        if e.strip(): print("     (it said: %s)" % e.strip()[-400:])
        if s.own: s.k.close()
    h = property(lambda s: s)                   # (as tools/shot.py has it)
KEY = {"ENTER": "Return", "ESC": "Escape", "UP": "Up", "DOWN": "Down", "LEFT": "Left", "RIGHT": "Right", "HOME": "Home", "END": "End", "DEL": "Delete", "BS": "BackSpace", "TAB": "Tab", "PGUP": "Prior", "PGDN": "Next", "SPACE": "space", "F4": 70}
def shot(h, name):
    if h.k.real: h.shot(name); return None
    a = h.grab(); png(a, name); return a
def typed(h, t):
    for x in re.findall(r"\{(\w+)\}|([^{}]+)", t):
        if x[0]: h.key(KEY.get(x[0], x[0]))
        else: h.text(x[1])
if __name__ == "__main__":
    a = sys.argv[1:]; size = "1920x1080"; args = []; out = "shot.png"
    while a and a[0] in ("-s", "-a", "-o"):
        if a[0] == "-s": size = a[1]
        elif a[0] == "-a": args = a[1].split()
        else: out = a[1]
        a = a[2:]
    r = Run(size=size, args=args); print(r.read(3))
    for x in a:
        if x[0] == "~": (r.text(x[2:]) if x[1:2] == "'" else r.key(x[1:])); time.sleep(.2); print(r.read(.3))
        elif x[0] == "@": r.shot(x[1:] + ".png")
        elif x[0] == "%": time.sleep(float(x[1:]))
        else: print(r.cmd(x))
    time.sleep(.3); r.shot(out); print(r.place()); print(r.logged()[-3000:]); r.close()
