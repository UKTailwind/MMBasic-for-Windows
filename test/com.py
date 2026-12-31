#!/usr/bin/env python3
"""com.py: the serial ports of MMBasic for Linux, on pseudo terminals (-compipe): every byte value both ways, a long block at speed, interrupts, two ports at once, a GPS's sentences
(made up), a port that goes away. About 15 s. Muted, no window."""
import os, pty, re, sys, tempfile, threading, time, tty
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME
HOME = tempfile.mkdtemp(prefix="mmb4w-com"); bad = 0
def port():
    m, s = pty.openpty(); tty.setraw(s); return m, s, os.ttyname(s)
E, G = port(), port(); got = bytearray()
def echo():
    while True:
        try: d = os.read(E[0], 4096)
        except OSError: return
        got.extend(d); k = 0
        while k < len(d): k += os.write(E[0], d[k:])
threading.Thread(target=echo, daemon=True).start()
def nmea(s): return ("$%s*%02X\r\n" % (s, __import__("functools").reduce(lambda a, b: a ^ ord(b), s, 0))).encode()
def gps():
    while True:
        try: os.write(G[0], nmea("GPGGA,120000.00,1000.0000,N,02000.0000,E,1,08,0.9,100.0,M,0.0,M,,") + nmea("GPRMC,120000.00,A,1000.0000,N,02000.0000,E,000.0,000.0,010127,,,A"))
        except OSError: return
        time.sleep(.3)
c = Con(port=2468, exe=os.path.join(HERE, "..", EXENAME), home=HOME, args=["-mute", "-local", "-compipe", "1=%s,22=%s" % (E[2], G[2])]); c.read(4)
def run(name, text, want, t=20):
    global bad
    open(os.path.join(HOME, "t.bas"), "w", newline="\r\n").write(text); c.send('RUN "t.bas"\r')
    o = re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", c.read(t)).replace("\r\n", "\n").split("\n", 1)[-1].rsplit("\n>", 1)[0].strip(); ok = re.fullmatch(want, o) is not None; bad += not ok
    print("%-34s %s" % (name, "ok" if ok else "WRONG " + repr(o[-400:])), flush=True)
run("every byte value, there and back", '''Dim integer i, w, a
Dim string s$
Open "COM1:115200" As #1
For i = 0 To 255
  Print #1, Chr$(i);
  Do While Loc(#1) = 0 : Loop
  a = Asc(Input$(1, #1))
  If a <> i Then Inc w
Next
Print w; " wrong"; Lof(#1) > 0
Close #1
''', r"0 wrong 1")
run("20,000 bytes, checked", '''Dim integer n, w, t
Dim string s$, b$
Open "COM1:921600,20000" As #1
For n = 0 To 199
  s$ = Right$("00000" + Str$(n), 5) + String$(95, 65 + n Mod 26)
  Print #1, s$;
Next
t = Timer
n = 0
Do While n < 200 And Timer - t < 8000
  If Loc(#1) >= 100 Then
    b$ = Input$(100, #1)
    If b$ <> Right$("00000" + Str$(n), 5) + String$(95, 65 + n Mod 26) Then Inc w
    Inc n
  EndIf
Loop
Print n; w
Close #1
''', r"200 0")
run("an interrupt for each ten bytes", '''Dim integer k, t
Dim string a$
Open "COM1:9600,1024,got,10" As #5
Print #5, "0123456789";
t = Timer : Do While k < 1 And Timer - t < 3000 : Loop
Print #5, "abcdefghij";
t = Timer : Do While k < 2 And Timer - t < 3000 : Loop
Print k; " "; a$
Close #5
End
Sub got
  Inc a$, Input$(10, #5)
  Inc k
End Sub
''', r"2 0123456789abcdefghij")
threading.Thread(target=gps, daemon=True).start()
run("a GPS on COM22, with COM1 open", '''Dim integer t
Open "COM1:9600" As #1
Open "COM22:9600" As GPS
t = Timer
Do While Not GPS(VALID) And Timer - t < 5000 : Loop
Print GPS(VALID); GPS(LATITUDE); GPS(LONGITUDE); " "; GPS(TIME); " "; GPS(DATE)
Print #1, "still here"; : Pause 100 : Print Input$(20, #1)
Close GPS
Close #1
''', r"1 10 20 12:00:00 01-01-2027\nstill here")
run("a port that is not there", 'Open "COM9:9600" As #1\n', r".*COM9 not found.*")
run("a port opened twice", 'Open "COM1:9600" As #1\nOpen "COM1:9600" As #2\n', r"(?s).*(in use|already open|Already).*")
c.send("CLOSE #1\r"); c.read(3)
c.send('OPEN "COM1:9600" AS #1\r'); c.read(3); os.close(E[1]); os.close(E[0]); time.sleep(.5)
run("the port goes away", 'Open "COM1:9600" As #1\nPrint #1, "x"\nPause 200\nPrint "on"\n', r"(?s).*(not found|on|rror).*")
c.send("PRINT 6*7\r"); o = c.read(4); ok = "42" in o; bad += not ok; print("%-34s %s" % ("and the prompt is there", "ok" if ok else "WRONG " + repr(o)))
c.p.kill(); c.p.wait(); print(bad, "wrong"); sys.exit(bad > 0)
