#!/usr/bin/env python3
"""wcmd.py: the words that only MMBasic for Windows has (win/wincmd.c), and that a program may still use them as its own names. About 15 s."""
import math, os, re, shutil, socket, struct, subprocess, sys, tempfile, threading, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME, WSL, wsl, drive
EXE = os.path.join(HERE, "..", EXENAME); HOME = tempfile.mkdtemp(prefix="mmb4w-wcmd"); bad = 0
def check(n, ok, what=""):
    global bad; bad += not ok; print("%-34s %s" % (n, "ok" if ok else "WRONG " + str(what)[-900:]))
def prog(name, text):
    with open(os.path.join(HOME, name), "w", newline="\r\n") as f: f.write(text)
def con(*args): c = Con(port=2497, exe=EXE, home=HOME, args=["-mute", "-local"] + list(args)); c.first = plain(c.read(4)); return c
def plain(x): return re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", x)
def run(c, name, text, t=20): prog(name, text); c.send('RUN "%s"\r' % name); return plain(c.read(t)).replace("\r\n", "\n").split("\n", 1)[-1].rsplit("\n>", 1)[0].strip("\n")

# a server: it says what it was sent, backwards, and closes at "bye"
srv = socket.socket(); srv.bind(("127.0.0.1", 0)); srv.listen(1); PORT = srv.getsockname()[1]
def serve():
    s = srv.accept()[0]
    while True:
        d = s.recv(1000)
        if not d or d == b"bye": s.close(); return
        s.sendall(d[::-1])
threading.Thread(target=serve, daemon=True).start()

def vlq(v):
    b = [v & 127]
    while v > 127: v >>= 7; b.insert(0, 128 | v & 127)
    return bytes(b)
def track(ev): d = b"".join(vlq(t) + e for t, e in ev) + b"\0\xff\x2f\0"; return b"MTrk" + struct.pack(">I", len(d)) + d
def events(f):
    b = open(f, "rb").read(); n = struct.unpack(">H", b[10:12])[0]; at = 14; out = []
    for tr in range(n):
        end = at + 8 + struct.unpack(">I", b[at + 4:at + 8])[0]; q = at + 8; t = 0; st = 0
        def var():
            nonlocal q; v = 0
            while True:
                c = b[q]; q += 1; v = v << 7 | c & 127
                if c < 128: return v
        while q < end:
            t += var(); s = b[q]
            if s & 128: q += 1
            else: s = st
            if s == 0xFF: k = b[q]; q += 1; m = var(); d = b[q:q + m]; q += m; e = (t, s, k, d)
            elif s >= 0xF0: m = var(); d = b[q:q + m]; q += m; e = (t, s, d); st = 0
            else: st = s; m = 1 if s & 0xE0 == 0xC0 else 2; e = (t, s, b[q:q + m]); q += m
            if e[1:3] != (0xFF, 0x2F): out.append(e)
        at = end
    return b[9], n, out, at == len(b)
t1 = track([(0, b"\xff\x51\x03\x07\xa1\x20"), (200, b"\xff\x01\x05hello"), (0, b"\xf0\x03\x01\x02\xf7")])
t2 = track([(0, b"\xc0\x05"), (0, b"\x90\x40\x60"), (96, b"\x40\x00"), (200, b"\x43\x60"), (20000, b"\x43\x00")])
t3 = track([(0, b"\xc1\x20"), (48, b"\x91\x30\x50"), (100, b"\x30\x00")])
open(os.path.join(HOME, "one.mid"), "wb").write(b"MThd" + struct.pack(">IHHH", 6, 1, 3, 96) + t1 + t2 + t3)

c = con()
r = run(c, "sys.bas", '''Dim string a$, i$
Dim integer b%(500), n
System "echo one & echo two", a$
Print Len(a$); Asc(Mid$(a$,5,1)); Asc(Mid$(a$,6,1))
System "for /l %i in (1,1,300) do @echo line %i", b%()
Print LLen(b%()); " "; LGetStr$(b%(), 2881, 10)
System "echo shown"
System "cd", a$
Print LCase$(Right$(a$, 3))
System "copy /b nul made.txt > nul &"
Pause 700
Print MM.INFO(EXISTS FILE "made.txt")
Print MM.INFO$(ENVVAR "OS"); "["; MM.INFO$(ENVVAR "NO_SUCH_NAME"); "]"
n = MM.INFO(FAST TIME)
Pause 5
Print MM.INFO(FAST TIME) > n
''')
if os.name != "nt":
    r = run(c, "sys.bas", '''Dim string a$, i$
Dim integer b%(500), n
System "echo one ; echo two", a$
Print Len(a$); Asc(Mid$(a$,4,1)); Asc(Mid$(a$,5,1))
System "for i in $(seq 300); do echo line $i; done", b%()
Print LLen(b%()); " "; LGetStr$(b%(), LLen(b%()) - 9, 10)
System "echo shown"
System "pwd", a$
Print LCase$(Right$(a$, 3))
System "echo x > made.txt &"
Pause 700
Print MM.INFO(EXISTS FILE "made.txt")
Print MM.INFO$(ENVVAR "TEMP"); "["; MM.INFO$(ENVVAR "NO_SUCH_NAME"); "]"
n = MM.INFO(FAST TIME)
Pause 5
Print MM.INFO(FAST TIME) > n
''')
want = "\n\r".join("line %d" % i for i in range(1, 301))
if os.name != "nt": check("SYSTEM", re.fullmatch(r" 8 10 13\n 2890 \n\rline 300\nshown\n%s\n 1\n/tmp\[\]\n 1" % re.escape(HOME[-3:].lower()), r.replace("  ", " ")), repr(r))
else: check("SYSTEM", r == " 9 10 13\n %d %s\nshown\n%s\n 1\nWindows_NT[]\n 1" % (len(want), want[-10:], HOME[-3:].lower()), repr(r))
r = run(c, "tcp.bas", '''Dim string s$
On Error Skip : TCP SEND "x"
Print MM.ERRMSG$
TCP CLIENT "localhost", %d
On Error Skip : TCP CLIENT "localhost", %d
Print MM.ERRMSG$
TCP SEND "abc def"
TCP RECEIVE s$
Print s$
TCP SEND "bye"
TCP RECEIVE s$
Print Len(s$)
TCP CLOSE
Print GetIP$("localhost"); GETIP$("127.0.0.5")
''' % (PORT, PORT))
check("TCP, GETIP$", "Not open" in r and "Already open" in r and "fed cba" in r and "\n 0\n127.0.0.1127.0.0.5" in r, r)
r = run(c, "own.bas", '''Option Explicit
Dim integer comport(5)
Dim string getip$(3)
comport(2) = 7 : getip$(1) = "mine"
Print comport(2); " "; getip$(1); tcp$(4)
Quit
System "x"
Restart 3
End
Sub Quit
  Print "my quit"
End Sub
Sub System a$
  Print "my system "; a$
End Sub
Sub Restart n
  Print "my restart"; n
End Sub
Function tcp$(n)
  tcp$ = "fn" + Str$(n)
End Function
''')
check("a program's own names", r == " 7 minefn4\nmy quit\nmy system x\nmy restart 3", r)
r = run(c, "math.bas", '''Dim float a(99), b(400)
Dim integer i, n
For i = 0 To 99 : a(i) = Sin(i / 5) : Next
n = Math(UPSAMPLE a(), b(), 8000, 24000)
Print n; " "; Str$(b(30), 0, 6); " "; Str$(b(31), 0, 6)
''')
def sinc(a): return 1.0 if a == 0 else math.sin(math.pi * a) / (math.pi * a)
def up(j): b = j / 3; i = int(b); a = b - i; return sum(math.sin((i + k) / 5) * sinc(x) for k, x in enumerate((2 + a, 1 + a, a, 1 - a, 2 - a, 3 - a)))
check("MATH(UPSAMPLE)", r.split() == ["283", "%.6f" % up(30), "%.6f" % up(31)], (r, up(30), up(31)))
r = run(c, "midi.bas", '''PLAY CONVERT "one.mid", "zero.mid"
On Error Skip : PLAY CONVERT "zero.mid", "x.mid"
Print MM.ERRMSG$
On Error Skip : PLAY CONVERT "midi.bas", "x.mid"
Print MM.ERRMSG$
''')
a, b = events(os.path.join(HOME, "one.mid")), events(os.path.join(HOME, "zero.mid"))
check("PLAY CONVERT", b[0] == 0 and b[1] == 1 and b[3] and [e[0] for e in b[2]] == sorted(e[0] for e in b[2]) and sorted(map(repr, a[2])) == sorted(map(repr, b[2])) and "format 0 already" in r and "not a MIDI file" in r, (r, b))
r = run(c, "words.bas", '''Dim integer i
Tron
i = 5
Troff
Print
Console "seen"
Backlight 50
GUI beep 50
Gamepad on
Gamepad vibrate 20
Gamepad stop
Gamepad off
Print Gamepad(LX); Gamepad(B); "["; Gamepad(T); "]"; Comport(250)
Turtle reset
Turtle pen colour RGB(red)
Turtle draw line 10,10,50,10
Turtle draw pixel 60,60
Turtle draw circle 200,200,30
Turtle draw turtle
Print Hex$(Pixel(30,10)); Hex$(Pixel(60,60)); Hex$(Pixel(230,200))
''')
check("TRON, CONSOLE, GAMEPAD, TURTLE", "[3][4]" in r and "seen" in r and "128 0[] 0" in r and r.endswith("FF0000FF0000FF0000"), r)
r = run(c, "modes.bas", '''Mode 21
Print MM.HRES; MM.VRES; MM.INFO(MODE)
Pixel 1919, 999, RGB(green)
Print Hex$(Pixel(1919, 999))
Mode 21, 16
Print MM.HRES; MM.VRES; MM.INFO(MODE)
Mode 22, 32
Print MM.HRES; MM.VRES; MM.INFO(MODE); MM.INFO(FONTWIDTH)
On Error Skip : Mode 20
Print MM.ERRMSG$
Mode -2
Print MM.HRES; MM.VRES; MM.INFO(MODE)
Mode 4
Print MM.HRES; MM.VRES; MM.INFO(MODE)
''')
check("MODE 21, 22 and -n", r.split() == "1920 1000 21.8 FF00 1920 1000 21.16 480 320 22.32 6".split() + "20 is invalid (valid is 1 to 19)".split() + "640 400 2.8 480 432 4.8".split(), r)
r = c.cmd("LIST COM PORTS"); check("LIST COM PORTS", "rror" not in r, r)
r = c.cmd("LIST FILE ALL \"own.bas\""); check("LIST FILE ALL", "End Function" in r, r)
r = c.cmd('PRINT GETIP$("no.such.host.invalid")', 15); check("an unknown host", "Not found" in r, r)
os.makedirs(os.path.join(HOME, "work", "deep"), exist_ok=True)
r = plain(c.cmd('OPTION DEFAULT PATH "work/deep"') + c.cmd('PRINT CWD$; MM.INFO(DEFAULT PATH); MM.INFO(OPTION DEFAULT PATH)') + c.cmd('CHDIR "A:/"') + c.cmd('CHDIR DEFAULT') + c.cmd('PRINT CWD$')
    + c.cmd('OPTION SEARCH PATH "/work/"') + c.cmd('CHDIR SEARCH') + c.cmd('PRINT CWD$') + c.cmd('OPTION DEFAULT PATH "nowhere"') + c.cmd('OPTION LIST') + c.cmd('PRINT MM.INFO(WIDTH); MM.INFO(FONTCOUNT); " "; MM.INFO$(PLATFORM)')
    + c.cmd('OPTION DEFAULT FONT 7') + c.cmd('PRINT MM.INFO(FONTWIDTH)'))
check("DEFAULT PATH, DEFAULT FONT", "A:/work/deepA:/work/deepA:/work/deep" in r and "\nA:/work/deep\r" in r and "\nA:/work\r" in r and 'DEFAULT PATH "A:/work/deep"' in r and re.search(" 100 224 MMBasic for (Windows|Linux)", r) and "\n 6\r" in r, r)
c.send("OPTION DEFAULT MODE 21\r"); time.sleep(2); c.s.close(); c.s = socket.create_connection(("127.0.0.1", c.port), 3); c.s.settimeout(.05); c.send("\r"); c.read(2)
r = c.cmd("PRINT MM.HRES; MM.VRES"); r2 = c.cmd("OPTION LIST"); check("OPTION DEFAULT MODE 21", "1920 1000" in r and "Default mode 21" in r2 and "1920x1000" in r2, r + r2)
c.send("QUIT\r"); time.sleep(1); check("QUIT", c.p.poll() == 0, c.p.poll()); c.close()
c = con(); r = plain(c.cmd("PRINT CWD$")); check("the default path at the start", "A:/work/deep" in r, r); c.close()
os.makedirs(os.path.join(HOME, "..", os.path.basename(HOME) + "x"), exist_ok=True); X = HOME + "x"
open(os.path.join(X, "away.bas"), "w").write('Pause 1500\nPrint "ran "; MM.CMDLINE$\nOpen "beside.txt" For Input As #1\nPrint Input$(5, #1)\nPrint Cwd$\n'); open(os.path.join(X, "beside.txt"), "w").write("there")
for n, f in (("started with a file elsewhere", os.path.join(X, "away.bas")),):
    c = con(f, "one", "two words"); check(n, "ran one two words" in c.first and "there" in c.first, c.first + c.read(2)); c.close()
prog("mine.bas", 'Pause 1500\nPrint "ran "; Cwd$\n'); c = con(os.path.join(HOME, "mine.bas")); check("started with a file in A:", "ran A:/" in c.first, c.first); c.close()
shutil.rmtree(HOME, ignore_errors=True); shutil.rmtree(X, ignore_errors=True)
print("%d wrong" % bad); sys.exit(bad > 0)
