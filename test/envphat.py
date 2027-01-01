#!/usr/bin/env python3
"""envphat.py [-fake]: envphat.bas on a Raspberry Pi with Pimoroni's Enviro pHAT on its connector: I2C and pin 7, and nothing else, are used. With Linux's own I2C
switched on (until the next restart: sudo dtparam i2c_arm=on) that is used, else MMBasic's own: it should be run both ways.
-fake: on any computer, the board's chips played by a few lines of BASIC, with the data sheet's example for the BMP280 (25.08 C, 1006.53 hPa). Muted, no window."""
import os, re, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME
FAKE = """Dim integer f(4, 255), ledon, gone
Sub startup
  Local integer i, q
  Restore cal
  For i = 0 To 11
    Read q
    f(0, &h88 + 2 * i) = q And 255 : f(0, &h89 + 2 * i) = (q >> 8) And 255
  Next
  For i = 0 To 5
    Read f(0, &hF7 + i)
  Next
  f(0, &hD0) = &h58 : f(1, &h0F) = &h49 : f(2, &h12) = &h44
  f(1, &h2D) = &h40 : f(1, &h08) = 0 : f(1, &h09) = &h10
End Sub
cal: Data 27504,26435,-1000,36477,-10685,3024,2855,140,-7,15500,-14600,6000
Data &h65,&h5A,&hC0,&h7E,&hED,&h00
Sub finish
End Sub
Sub lamp(on1 As integer)
  ledon = on1
End Sub
Function chip(a As integer) As integer
  chip = Choice(a = BMP, 0, Choice(a = ACC, 1, Choice(a = COL, 2, Choice(a = &h49, 3, 4))))
End Function
Sub probe(a As integer)
  gone = chip(a) = 4
End Sub
Sub send(a As integer, r As integer, m As integer)
  Local integer i
  For i = 1 To m
    f(chip(a), (r And Choice(a = BMP, 255, Choice(a = COL, 31, 127))) + i - 1) = w(i)
  Next
  If a = &h49 Then f(3, 0) = &h22 : EndIf
End Sub
Sub rd(a As integer, r As integer, m As integer)
  Local integer i
  f(2, &h14) = 100 : f(2, &h15) = 4 + ledon * 3
  For i = 0 To m - 1
    b(i) = f(chip(a), (r And Choice(a = BMP, 255, Choice(a = COL, 31, 127))) + i)
  Next
End Sub
"""
s = open(os.path.join(HERE, "envphat.bas")).read(); fake = "-fake" in sys.argv[1:]
if fake:
    i = s.index("' ---- the board itself"); j = s.index("' ---- to here"); f = FAKE.replace("  If a = &h49 Then f(3, 0) = &h22 : EndIf\n", "  If a = &h49 Then f(3, 0) = &h22\n"); dim, subs = f.split("\n", 1)
    s = s[:i].replace("Dim string s\n", "Dim string s\n" + dim + "\n") + subs + s[j:]; s = s.replace("MM.I2C", "gone")
H = tempfile.mkdtemp(prefix="mmb4w-env"); open(os.path.join(H, "t.bas"), "w", newline="\r\n").write(s)
c = Con(port=2473 if fake else 2472, exe=os.path.join(HERE, "..", EXENAME), home=H, args=["-mute", "-local"]); c.read(4); c.send('RUN "t.bas"\r'); o = re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", c.read(25)).replace("\r", "")
c.send("QUIT\r"); print(o.split("\n", 1)[-1].rsplit("\n>", 1)[0]); ok = re.search(r"^0 wrong$", o, re.M) is not None
if fake and not ("25.08" in o and "1006.53" in o): ok = False; print("WRONG: not the data sheet's 25.08 C and 1006.53 hPa")
sys.exit(not ok)
