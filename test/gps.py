#!/usr/bin/env python3
"""gps.py [COMn [file]]: a real COM device, a GPS receiver (u-blox 7 on USB, COM25 if none is named; on a Raspberry Pi COM1, pins 8 and 10): read as a file, with an interrupt, written to
(a u-blox question that changes nothing), opened again and again, and as a GPS (not with "file"; it needs the sky). Muted. About 25 s. The place it gives is not shown."""
import os, re, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME
PORT = sys.argv[1] if len(sys.argv) > 1 else "COM25"; HOME = tempfile.mkdtemp(prefix="mmb4w-gps"); bad = 0
FILE = r'''Option Explicit
Option Default Integer
Dim n, i, good, badsum, ints, t, polled, x
Dim String l$, c$
Print "COMPORT(25)"; ComPort(25); "  COMPORT(99)"; ComPort(99)
Open "COM25:9600" As #1
On Error Skip : Open "COM25:9600" As #2 : Print "opened twice: "; MM.ErrMsg$ : On Error Clear
t = Timer + 5000
Do While Timer < t
  Line Input #1, l$
  l$ = Field$(l$, 1, Chr$(13))
  If Left$(l$, 1) = Chr$(10) Then l$ = Mid$(l$, 2)
  If Left$(l$, 1) = "$" And Instr(l$, "*") > 0 Then
    x = 0 : For i = 2 To Instr(l$, "*") - 1 : x = x Xor Asc(Mid$(l$, i, 1)) : Next
    If Hex$(x, 2) = Mid$(l$, Instr(l$, "*") + 1, 2) Then Inc good Else Inc badsum
    If Not Instr(c$, Mid$(l$, 2, 5)) Then c$ = c$ + " " + Mid$(l$, 2, 5)
  EndIf
Loop
Print "sentences right"; good; " wrong"; badsum; " kinds:"; c$
' the receiver asked for its version (UBX MON-VER: it only answers)
l$ = Chr$(&HB5) + Chr$(&H62) + Chr$(10) + Chr$(4) + Chr$(0) + Chr$(0) + Chr$(&H0E) + Chr$(&H34)
Do While Loc(#1) : c$ = Input$(200, #1) : Loop
Print #1, l$;
t = Timer + 1500 : l$ = ""
Do While Timer < t And Not polled
  l$ = Right$(l$, 100) + Input$(60, #1)                 ' (by a wire it comes a few characters at a time)
  polled = Instr(l$, Chr$(&HB5) + "b" + Chr$(10) + Chr$(4)) > 0
Loop
Print "asked and answered"; polled
Print
Close #1
For i = 1 To 10 : Open "COM25:115200" As #1 : Pause 20 : Close #1 : Next : Print "opened and closed 10 times"
Open "COM25:9600,1024,Rx,200" As #1
Pause 5000 : Close #1
Print "interrupts"; ints; " with"; n; " characters"
Print "DONE"
End
Sub Rx
  Inc ints
  Inc n, Len(Input$(200, #1))
End Sub
'''
GPS = r'''Option Explicit
Option Default Integer
Dim i
Dim Float alt!, az!
Open "COM25:9600" As GPS
For i = 1 To 40
  Pause 500
  If GPS(VALID) Then Exit For
Next
Print "valid"; GPS(VALID); " after"; i / 2; " s, satellites"; GPS(SATELLITES); " fix"; GPS(FIX); " DOP"; GPS(DOP)
Print "GPS "; GPS(DATE); " "; GPS(TIME); "   this PC "; Date$; " "; Time$
Print "latitude sensible"; Abs(GPS(LATITUDE)) > 0.1 And Abs(GPS(LATITUDE)) <= 90; " longitude sensible"; Abs(GPS(LONGITUDE)) <= 180
Print "altitude sensible"; GPS(ALTITUDE) > -100 And GPS(ALTITUDE) < 9000; " speed"; GPS(SPEED); " track sensible"; GPS(TRACK) >= 0 And GPS(TRACK) <= 360
If GPS(VALID) Then
  Print "sidereal"; GPS(SIDEREAL)
  STAR SUN alt!, az!
  Print "sun: altitude sensible"; Abs(alt!) <= 90; " azimuth sensible"; az! >= 0 And az! <= 360
EndIf
Close GPS
Option TimeZone 1
Open "COM25:9600" As GPS
Pause 4000 : Print "an hour on: GPS "; GPS(TIME); "  clock "; Time$
Close GPS
Option TimeZone OFF
Print "DONE"
'''
c = Con(port=2478, exe=os.path.join(HERE, "..", EXENAME), home=HOME, args=["-mute"]); c.read(4)
def run(text, t, *want):
    global bad
    with open(os.path.join(HOME, "t.bas"), "w", newline="\r\n") as f: f.write(text.replace("COM25", PORT).replace("COMPORT(25)", "COMPORT(%s)" % PORT[3:]).replace("ComPort(25)", "ComPort(%s)" % PORT[3:]))
    c.send('RUN "t.bas"\r'); o = re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", c.read(t)).replace("\r", ""); print(o.split("\n", 1)[-1].strip())
    for w in want:
        if not re.search(w, o): bad += 1; print("WRONG: no", w)
run(FILE, 40, r"COMPORT\(\d+\) 1  COMPORT\(99\) 0", "opened twice: Already open", r"right (2[5-9]|[3-9]\d) wrong 0 .*G[PN]RMC", "answered 1", "10 times", r"interrupts [1-9]", "DONE")
if "file" not in sys.argv: run(GPS, 45, r"valid 1 ", r"latitude sensible 1 longitude sensible 1", "altitude sensible 1", "sun: altitude sensible 1 azimuth sensible 1", r"an hour on: GPS (\d\d:\d\d):\d\d  clock \1", "DONE")
c.close(); print(bad, "wrong"); sys.exit(bad > 0)
