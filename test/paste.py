"""Pasting: at the prompt, in AUTOSAVE, in INPUT, in a program that reads the keys, and in the editor, both ways.
In a window station of its own, whose clipboard is not the user's: nothing here touches what he has copied.
usage: python test/paste.py [port]"""
import ctypes, ctypes.wintypes as W, os, sys, time, shutil, subprocess
if len(sys.argv) < 3:                           # its three parts, one after another: Windows gives them the same station, so one clipboard
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 2860; bad = []
    for i, w in enumerate(("prompt", "autosave", "editor")):
        if subprocess.run([sys.executable, os.path.abspath(__file__), str(port + i), w]).returncode: bad.append(w)
    print("wrong: " + " ".join(bad) if bad else "all right"); sys.exit(len(bad))
part = sys.argv[2]
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.join(HERE, "tools"))
u, k = ctypes.WinDLL("user32", use_last_error=True), ctypes.WinDLL("kernel32", use_last_error=True)
for f in (u.CreateWindowStationW, u.CreateDesktopW, u.GetClipboardData, u.SetClipboardData, k.GlobalAlloc, k.GlobalLock): f.restype = ctypes.c_void_p
u.CreateWindowStationW.argtypes = [ctypes.c_wchar_p, W.DWORD, W.DWORD, ctypes.c_void_p]; u.SetProcessWindowStation.argtypes = [ctypes.c_void_p]
u.CreateDesktopW.argtypes = [ctypes.c_wchar_p, ctypes.c_void_p, ctypes.c_void_p, W.DWORD, W.DWORD, ctypes.c_void_p]; u.SetThreadDesktop.argtypes = [ctypes.c_void_p]
u.SetClipboardData.argtypes = [W.UINT, ctypes.c_void_p]; k.GlobalAlloc.argtypes = [W.UINT, ctypes.c_size_t]; k.GlobalLock.argtypes = k.GlobalUnlock.argtypes = [ctypes.c_void_p]
seq0 = u.GetClipboardSequenceNumber()
ws = u.CreateWindowStationW(None, 0, 0x37F | 0xF0000, None)
if not ws or not u.SetProcessWindowStation(ws): sys.exit("no window station of its own: error %d" % ctypes.get_last_error())
dk = u.CreateDesktopW("default", None, None, 0, 0x1FF | 0xF0000, None)
if not dk or not u.SetThreadDesktop(dk): sys.exit("no desktop of its own: error %d" % ctypes.get_last_error())
import shot
class SI(ctypes.Structure): _fields_ = [("cb", W.DWORD), ("r", W.LPWSTR), ("desk", W.LPWSTR), ("title", W.LPWSTR), ("n", W.DWORD * 8), ("w", W.WORD * 2), ("p", ctypes.c_void_p), ("h", ctypes.c_void_p * 3)]
class PI(ctypes.Structure): _fields_ = [("hp", ctypes.c_void_p), ("ht", ctypes.c_void_p), ("pid", W.DWORD), ("tid", W.DWORD)]
u.GetUserObjectInformationW.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, W.DWORD, ctypes.c_void_p]; k.TerminateProcess.argtypes = [ctypes.c_void_p, W.UINT]
name = ctypes.create_unicode_buffer(200); u.GetUserObjectInformationW(ws, 2, name, 400, None)
class Popen:                                    # subprocess's, the program put on this desktop by name (left to itself it opens on the user's)
    def __init__(s, a):
        si = SI(); si.cb = ctypes.sizeof(SI); si.desk = name.value + "\\default"; pi = PI(); line = ctypes.create_unicode_buffer(subprocess.list2cmdline(a))
        if not k.CreateProcessW(None, line, None, None, False, 0, None, None, ctypes.byref(si), ctypes.byref(pi)): sys.exit("not started: error %d" % ctypes.get_last_error())
        s.pid, s._handle = pi.pid, pi.hp
    def kill(s): k.TerminateProcess(s._handle, 1)
shot.subprocess.Popen = Popen
u.CreateWindowExW.restype = W.HWND; u.CreateWindowExW.argtypes = [W.DWORD, ctypes.c_wchar_p, ctypes.c_wchar_p, W.DWORD] + [ctypes.c_int] * 4 + [ctypes.c_void_p] * 4
u.OpenClipboard.argtypes = u.DestroyWindow.argtypes = [W.HWND]
def put(t):                                      # (its window goes at once: the clipboard's owner is told when it is emptied, and waited for)
    me = u.CreateWindowExW(0, "STATIC", "t", 0, 0, 0, 0, 0, None, None, None, None)
    b = t.encode("utf-16le") + b"\0\0"; h = k.GlobalAlloc(2, len(b)); ctypes.memmove(k.GlobalLock(h), b, len(b)); k.GlobalUnlock(h)
    for i in range(50):
        if u.OpenClipboard(me): break
        time.sleep(.01)
    u.EmptyClipboard(); u.SetClipboardData(13, h); u.CloseClipboard(); u.DestroyWindow(me)
def got():
    for i in range(50):
        if u.OpenClipboard(None): break
        time.sleep(.01)
    h = u.GetClipboardData(13); s = ctypes.wstring_at(k.GlobalLock(h)) if h else None
    if h: k.GlobalUnlock(h)
    u.CloseClipboard(); return s
wrong = 0
def check(what, ok, more=""):
    global wrong; wrong += not ok; print("%s %s%s" % ("ok   " if ok else "WRONG", what, "" if ok else "  " + repr(more)[:300]), flush=True)
def chord(r, *v):
    for x in v[:-1]: shot.press(r.h, x, up=False); time.sleep(.02)
    shot.press(r.h, v[-1])
    for x in v[-2::-1]: shot.press(r.h, x, down=False)
    time.sleep(.05)
CTRL, SHIFT, INS, V = 0x11, 0x10, 0x2D, 0x56; shot.EXT = set(shot.EXT) | {INS}
port = int(sys.argv[1])
H = os.path.join(shot.T, "pastehome%d" % port); shutil.rmtree(H, ignore_errors=True); os.makedirs(H)
r = shot.Run(home=H, port=port, args=["-local", "-flash", H + "/f.bin"])
if not r.h: r.close(); sys.exit("WRONG its window is not on the desktop of its own: stopped")
time.sleep(1); r.read(.5)
def disk(n):
    p = os.path.join(H, n); return open(p, "rb").read() if os.path.exists(p) else None
def cmd(t, w=.5): r.send(t); return r.read(w)
if part == "prompt":
 # the prompt
 put("PRINT 6*7"); chord(r, CTRL, V); a = r.read(.3); shot.typed(r.h, "{ENTER}"); b = r.read(.3); check("prompt: Ctrl+V, then Enter", "PRINT 6*7" in a and "42" in b, (a, b))
 put("PRINT 100+1\r\nPRINT \u201ctwo\u201d; 2\u20131\r\n"); chord(r, SHIFT, INS); a = r.read(.6); check("prompt: Shift+Insert, two lines, a web page's quotes and dash", "101" in a and "two 1" in a, a)
 put("PRINT 200+2\nPRINT\t3*3\n"); chord(r, CTRL, SHIFT, V); a = r.read(.6); check("prompt: Ctrl+Shift+V, LF ends and a tab", "202" in a and "\r\n 9" in a, a)
if part == "autosave":
  # AUTOSAVE
 prog = "".join("' line %d %s\r\n" % (i, "x" * (i % 60)) for i in range(1, 41)) + "FOR i = 1 TO 3\r\n  PRINT \"hello\"; i\r\nNEXT\r\nEND"
 for name, text, end in (("crlf", prog, "{F1}"), ("lf", prog.replace("\r\n", "\n"), None)):
     r.send('AUTOSAVE "%s.bas"' % name); r.read(.6); put(text); chord(r, CTRL, V); r.read(1)
     if end: shot.typed(r.h, end)
     else: chord(r, CTRL, 0x5A)
     a = r.read(1); f = disk(name + ".bas"); check("AUTOSAVE: %d lines with %s ends, then %s: the file is the text" % (text.count("\n") + 1, name.upper(), end or "Ctrl+Z"), f == prog.encode(), (len(prog), len(f or b""), (f or b"")[:90], a[-200:]))
 a = cmd('RUN "crlf.bas"', .6); check("AUTOSAVE: the program runs", "hello 3" in a, a[-200:])
 r.send('AUTOSAVE "two.bas"'); r.read(.6); put(prog); chord(r, CTRL, V); r.read(.8); shot.typed(r.h, "{F2}"); a = r.read(1); check("AUTOSAVE: ended with F2, saved and run", "hello 3" in a and disk("two.bas") == prog.encode(), a[-200:])
 big = "".join("PRINT %d ' %s\r\n" % (i, "abcdefghij" * 6) for i in range(1, 5201)); r.send('AUTOSAVE "big.bas"'); r.read(.6); put(big); t = time.time(); chord(r, CTRL, V); o = ""
 while "PRINT 5200 '" not in o and time.time() < t + 40: o = o[-200:] + r.read(.2)
 t = time.time() - t; r.read(.5); shot.typed(r.h, "{F1}"); r.read(3); f = disk("big.bas"); check("AUTOSAVE: a long program, %d KB, in %.1f s" % (len(big) // 1024, t), f == big.encode(), (len(big), len(f or b"")))
 r.send('AUTOSAVE "stop.bas"'); r.read(.6); put(big); chord(r, CTRL, V); time.sleep(.15); chord(r, CTRL, 0x43); a = r.read(1); b = cmd("PRINT 5*5", .5); check("AUTOSAVE: Ctrl+C in the middle: the rest is not typed at the prompt", b.count("PRINT") <= 1 and "25" in b, (a[-120:], b[:200]))
if part == "prompt":
  # INPUT and a program that reads the keys
 open(H + "/in.bas", "w").write('INPUT "n"; a$\nLINE INPUT "l"; b$\nPRINT "[";a$;"][";b$;"]"\n'); r.send('RUN "in.bas"'); r.read(.5); put("first\r\nsecond, with a comma\r\n"); chord(r, CTRL, V); a = r.read(.6); check("INPUT and LINE INPUT", "[first][second, with a comma]" in a, a)
 open(H + "/key.bas", "w").write('PRINT "go"\nt = TIMER + 1500\nDO WHILE TIMER < t\n  k$ = INKEY$\n  IF k$ <> "" THEN PRINT "key"; ASC(k$)\nLOOP\n'); r.send('RUN "key.bas"'); r.read(.4); put("NO"); chord(r, CTRL, V); a = r.read(.4); chord(r, CTRL, SHIFT, V); b = r.read(1.6); check("a program with INKEY$: Ctrl+V is its key 22; Ctrl+Shift+V pastes", "key 22" in a and "key 78" not in a and "key 78" in b and "key 79" in b, (a, b))
if part == "editor":
  # the editor
 def edit(n, *do):
     r.send('EDIT "%s"' % n); r.read(1.2)
     for d in do: d(); r.read(.25)
     shot.typed(r.h, "{F1}"); r.read(1); f = disk(n); return (f or b"").replace(b"\r\n", b"\n")
 K = lambda t: lambda: shot.typed(r.h, t)
 two = "IF a THEN\r\n    PRINT \u2018x\u2019\r\n\tPRINT 1\r\nENDIF\r\n"; want = b"IF a THEN\n    PRINT 'x'\n\tPRINT 1\nENDIF\n"
 for how, key in (("Ctrl+V", (CTRL, V)), ("Shift+Insert", (SHIFT, INS)), ("Ctrl+Shift+V", (CTRL, SHIFT, V)), ("F5", (0x74,))):
     n = "e%d.bas" % len(key) + how[0] + ".bas"; open(H + "/" + n, "w").write("' top\n"); put(two); f = edit(n, lambda: chord(r, *key)); check("editor: %s: the text as it was, its indents kept" % how, f.startswith(want + b"' top"), f)
 open(H + "/c.bas", "w", newline="").write("one\ntwo\nthree\n"); put("OLD"); f = edit("c.bas", K("{F4}"), K("{DOWN}"), K("{DOWN}"), K("{F5}"), lambda: check("editor: copied text is on Windows' clipboard, with its line ends", got() == "one\r\ntwo\r\n", got()), lambda: chord(r, CTRL, V)); check("editor: its own copy pasted", f in (b"one\ntwo\none\ntwo\nthree\n", b"one\ntwo\n" + b"one\ntwo\nthree\n"), f)
 open(H + "/d.bas", "w", newline="").write("one\ntwo\nthree\n"); f = edit("d.bas", K("{F4}"), K("{DOWN}"), K("{F5}"), lambda: put("NEWER "), lambda: chord(r, CTRL, V)); check("editor: text copied in another program after that is pasted instead", f == b"NEWER one\ntwo\nthree\n", f)   # (after a copy the editor goes back to where the mark began)
 open(H + "/f.bas", "w", newline="").write("one\ntwo\nthree\n"); f = edit("f.bas", K("{F3}"), lambda: put("three\r\nnot this"), lambda: chord(r, CTRL, V), K("{ENTER}"), K("Z")); check("editor: a word pasted at Find, its first line only", f == b"one\ntwo\nZthree\n", f)
a = cmd("PRINT 3+4", .5); check("the prompt after it all", " 7" in a, a)
r.close(); print("%d wrong" % wrong); sys.exit(wrong > 0)
