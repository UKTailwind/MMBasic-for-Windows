#!/usr/bin/env python3
"""wires.py [part ...]: a Raspberry Pi's connector with fourteen wires, each from one pin to another, so that MMBasic receives what it sends. Nothing else may be connected.
First it looks where the wires are, in a way that harms nothing whatever is connected: with the pull resistors alone, then with one open-drain output at a time. Only if that is right are
pins driven. A wire that is missing leaves out its own tests and is named. Parts: levels edges count pwm pulse bits ir spi com guide. -look: only where the wires are. Muted, no window."""
import os, re, sys, tempfile; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME
WIRES = [(8, 10), (19, 21), (38, 35), (23, 40), (12, 13), (36, 15), (22, 18), (29, 24), (31, 7), (16, 11), (33, 32), (37, 26), (3, 27), (5, 28)]         # (the first of each sends)
ALL = sorted(sum(WIRES, ())); UP = (3, 5, 27, 28); a = sys.argv[1:]; LOOK = "-look" in a; a = [x for x in a if x != "-look"]; bad = 0
HOME = tempfile.mkdtemp(prefix="mmb4w-wires"); c = Con(port=2475, exe=os.path.join(HERE, "..", EXENAME), home=HOME, args=["-mute", "-local"]); c.read(4)
def basic(text, t=20):
    open(os.path.join(HOME, "t.bas"), "w", newline="\r\n").write(text); c.send('RUN "t.bas"\r'); o = c.read(t)
    return re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", o).replace("\r\n", "\n").split("\n", 1)[-1].rsplit("\n>", 1)[0].strip()
def check(name, got, want):
    global bad
    ok = got == "ok" if want == "ok" else re.fullmatch(want, got) is not None; bad += not ok; print("%-50s %s" % (name, "ok" if ok else "WRONG " + repr(got[-400:]) + ("" if want == "ok" else " wanted " + want)), flush=True)
def part(n): return not a or n in a
def done():
    c.close(); print("%d wrong" % bad); sys.exit(bool(bad))
# ---- what Linux has for itself ----
SER = os.path.exists("/dev/ttyAMA0") if "Pi 5" in open("/proc/device-tree/model").read() else os.path.exists("/dev/serial0"); TAKEN = ([3, 5] if os.path.exists("/dev/i2c-1") else []) + ([19, 21, 23, 24, 26] if os.path.exists("/dev/spidev0.0") else []) + ([8, 10] if SER else [])
FREE = [p for p in ALL if p not in TAKEN]; W = [w for w in WIRES if w[0] in FREE and w[1] in FREE]
if TAKEN: print("(Linux has pins %s for itself: their wires are not looked at)" % " ".join(map(str, TAKEN)))
# ---- where the wires are: first by the pull resistors, no pin driven ----
data = "Data %s\n" % ",".join(map(str, FREE)); n = len(FREE)
o = basic("Option Explicit\nOption Default None\nDim integer i, k, p(%d)\nFor i = 1 To %d : Read p(i) : Next\nFor k = 0 To 1\n For i = 1 To %d\n  If k Then\n   SetPin p(i), DIN, PULLUP\n  Else\n   SetPin p(i), DIN, PULLDOWN\n  EndIf\n Next\n Pause 5\n For i = 1 To %d : Print Str$(Pin(p(i))); : Next\n Print\nNext\n" % (n, n, n, n) + data).split("\n")
if len(o) != 2 or any(len(l) != n for l in o): print("the inputs could not be read:", o); bad = 1; done()
high = [p for p, v in zip(FREE, o[0]) if v == "1" and p not in UP]; low = [p for p, v in zip(FREE, o[1]) if v == "0"]
check("no pin is joined to 3.3 V, 5 V or ground", "ok" if not high and not low else "held high: %s; held low: %s" % (high, low), "ok")
if high or low: print("Nothing was driven. Switch the Pi off and look at the wires of those pins."); done()
# ---- then one open-drain output low at a time, every other pin an input that is pulled up
o = basic("Option Explicit\nOption Default None\nDim integer i, k, p(%d)\nFor i = 1 To %d : Read p(i) : SetPin p(i), DIN, PULLUP : Next\nFor k = 1 To %d\n SetPin p(k), OOUT : Pin(p(k)) = 0 : Pause 2\n Print Str$(p(k)); \":\";\n For i = 1 To %d\n  If i <> k Then\n   If Pin(p(i)) = 0 Then Print Str$(p(i)); \" \";\n  EndIf\n Next\n Print\n Pin(p(k)) = 1 : SetPin p(k), DIN, PULLUP : Pause 1\nNext\n" % (n, n, n, n) + data)
J = {int(l.split(":")[0]): [int(x) for x in l.split(":")[1].split()] for l in o.split("\n") if re.match(r"\d+:", l)}; there = [w for w in W if J.get(w[0]) == [w[1]] and J.get(w[1]) == [w[0]]]; should = {x: y for w in W for x, y in (w, w[::-1])}
odd = sorted({tuple(sorted((p, q))) for p, l in J.items() for q in l if should.get(p) != q}); gone = [w for w in W if w not in there]
check("every wire is where it should be", "ok" if not odd and not gone and len(J) == n else "missing: %s; joined but should not be: %s" % (" ".join("%d-%d" % w for w in gone) or "none", " ".join("%d-%d" % w for w in odd) or "none"), "ok")
if odd: print("Nothing was driven. Switch the Pi off and put those wires right."); done()
if LOOK: done()
H = "Option Explicit\nOption Default None\n"
if part("levels"):
    for x, y in there + [(y, x) for x, y in there]:
        R = basic(H + "Dim integer i, e\nSetPin %d, DIN\nSetPin %d, DOUT\nFor i = 1 To 2000\n Pin(%d) = i And 1\n If Pin(%d) <> (i And 1) Then Inc e\nNext\nPrint e" % (y, x, x, y)); check("pin %d to %d, 2000 changes" % (x, y), R, "0")
    x = [w for w in there if not set(w) & set(UP)]; m = len(x)
    R = basic(H + "Dim integer i, k, e, v, s(%d), r(%d)\nFor i = 1 To %d : Read s(i), r(i) : SetPin r(i), DIN : SetPin s(i), DOUT : Next\nFor k = 1 To 500\n v = Int(Rnd * %d)\n For i = 1 To %d : Pin(s(i)) = (v >> i) And 1 : Next\n For i = 1 To %d\n  If Pin(r(i)) <> ((v >> i) And 1) Then Inc e\n Next\nNext\nPrint e\nData %s" % (m, m, m, 1 << m + 1, m, m, ",".join("%d,%d" % w for w in x))); check("all %d at once, 500 patterns" % m, R, "0")
if part("edges"):
    for x, y in [w for w in ((16, 11), (33, 32), (37, 26)) if w in there]:
        for k, w in (("INTH", 300), ("INTL", 300), ("INTB", 600)): check("%s on pin %d, 300 pulses" % (k, y), basic(H + "Dim integer n, i\nSetPin %d, DOUT\nPin(%d) = 0\nSetPin %d, %s, hit\nPause 5\nFor i = 1 To 300\n Pin(%d) = 1 : Pause 1 : Pin(%d) = 0 : Pause 1\nNext\nPause 10\nPrint n\nEnd\nSub hit\n Inc n\nEnd Sub" % (x, x, y, k, x, x)), "%d" % w)
PW = {(12, 13): "PWM 1, %s, %s", (22, 18): "PWM 1, %s, , %s", (29, 24): "PWM 1, %s, , , %s", (36, 15): "PWM 2, %s, %s", (31, 7): "PWM 2, %s, , %s"}; PW = {w: t for w, t in PW.items() if w in there}
if part("count"):
    for (x, y), t in PW.items():
        check("pin %d counts 1000 pulses" % y, basic(H + "Dim integer i\nSetPin %d, DOUT\nPin(%d) = 0\nSetPin %d, CIN\nPause 5\nFor i = 1 To 1000 : Pin(%d) = 1 : Pause 0.05 : Pin(%d) = 0 : Pause 0.05 : Next\nPause 20\nPrint Pin(%d)" % (x, x, y, x, x, y)), "1000")      # (as fast as BASIC can, without the pauses, is more than Linux reports)
    w = "Dim integer f\nDim float v\nFor f = 1 To 4\n %s\n SetPin %d, FIN, 400\n Pause 1000\n v = Pin(%d)\n Print Str$(v); \" \";\n SetPin %d, OFF\nNext"
    for (x, y), t in PW.items():
        R = basic(H + w % (t % ("Choice(f = 1, 50, Choice(f = 2, 1000, Choice(f = 3, 10000, 20000)))", "50"), y, y, y)); V = [float(v) for v in R.split()] if re.fullmatch(r"[\d. ]+", R) else []
        check("pin %d: frequencies from pin %d" % (y, x), "ok" if len(V) == 4 and all(abs(v - f) <= max(3, f * .02) for v, f in zip(V, (50, 1000, 10000, 20000))) else R, "ok")
    for (x, y), t in PW.items():
        if y != 18: R = basic(H + t % ("200", "50") + "\nSetPin %d, PIN, 10\nPause 500\nPrint Str$(Pin(%d), 0, 3)" % (y, y)); check("pin %d: a period of 5 ms" % y, "ok" if re.fullmatch(r"[\d.]+", R) and abs(float(R) - 5) < .1 else R, "ok")
if part("pwm"):
    for (x, y), t in PW.items():
        R = basic(H + "Dim integer k, i\nDim float d, s, m\nSetPin %d, DIN\nFor k = 1 To 3\n d = Choice(k = 1, 10, Choice(k = 2, 50, 90))\n %s\n Pause 60\n s = 0 : m = 0\n For i = 1 To 50 : s = s + Pulsin(%d, 1) : Next\n Print Str$(s / 50, 0, 0); \" \";\nNext" % (y, t % ("100", "d"), y)); V = [float(v) for v in R.split()] if re.fullmatch(r"[\d. ]+", R) else []
        check("pin %d: 10, 50 and 90 %% of 10 ms" % x, "ok" if len(V) == 3 and all(abs(v - w) < 250 for v, w in zip(V, (1000, 5000, 9000))) else R, "ok")
    if (12, 13) in there:
        R = basic(H + "Dim integer i\nDim float p, lo = 1e9, hi, s\nSetPin 13, DIN\nServo 1, 1.5\nPause 100\nFor i = 1 To 100\n p = Pulsin(13, 1) : s = s + p : lo = Min(lo, p) : hi = Max(hi, p)\nNext\nPrint Str$(s / 100, 0, 0); \" \"; Str$(lo, 0, 0); \" \"; Str$(hi, 0, 0)")
        V = [float(v) for v in R.split()] if re.fullmatch(r"[\d. ]+", R) else []; check("SERVO: 1500 us%s" % (", least %.0f, most %.0f" % tuple(V[1:]) if len(V) == 3 else ""), "ok" if len(V) == 3 and abs(V[0] - 1500) < 40 else R, "ok")
if part("pulse") and (16, 11) in there:
    for ms in (0.05, 0.5, 2, 20):
        R = basic(H + "Dim integer n, i\nDim float t(9), s\nSetPin 16, DOUT\nPin(16) = 0\nSetPin 11, INTB, hit\nPause 5\nFor i = 1 To 5 : Pulse 16, %g : Pause 30 : Next\nPrint n\nEnd\nSub hit\n Inc n\nEnd Sub" % ms); check("PULSE of %g ms: five, both edges seen" % ms, R, "10")
if part("bits") and (36, 15) in there:          # BITSTREAM: as many changes as it is told, and in the time it is told (it waited for ever once)
    for m, w in (("", "push-pull"), (", 1", "open-collector")):
        R = basic(H + "Dim integer a(20), i\nDim float t\nFor i = 0 To 19 : a(i) = 5000 : Next\nSetPin 36, %s\nPin(36) = %d\nSetPin 15, CIN%s\nPause 20 : Pin(15) = 0\nt = Timer : Bitstream 36, 20, a()%s : t = Timer - t : Pause 20\nIf Pin(15) = 10 And t > 99 And t < 112 Then\n Print \"ok\"\nElse\n Print Pin(15); t\nEndIf" % ("OOUT" if m else "DOUT", bool(m), ", 2" if m else "", m))
        check("BITSTREAM 36, %s: 10 pulses in 100 ms" % w, R, "ok")
if part("ir") and (33, 32) in there:            # an infra-red remote's messages (NEC), played by BITSTREAM and read by IR
    R = basic(H + """Dim integer a(70), r(3), b, n, k, i, dev, key, got(60), cnt, x
SetPin 33, DOUT : Pin(33) = 1
IR dev, key, hit
r(0) = 9000 : r(1) = 2250 : r(2) = 562 : r(3) = 1
For x = 1 To 3
  Pause 200 : a(0) = 9000 : a(1) = 4500 : n = 2 : b = &HFF00 + Choice(x = 2, 21, 8) * &H10000 + (255 - Choice(x = 2, 21, 8)) * &H1000000
  For i = 0 To 31 : a(n) = 562 : a(n + 1) = Choice((b >> i) And 1, 1688, 562) : Inc n, 2 : Next
  a(n) = 562 : a(n + 1) = 1
  Bitstream 33, n + 2, a() : Pin(33) = 1
  For k = 1 To 2 : Pause 42 + 53 * (k > 1) : Bitstream 33, 4, r() : Pin(33) = 1 : Next
Next
Pause 50 : IR Close
For i = 1 To cnt : Print Str$(got(i)); " "; : Next : Print
End
Sub hit
  Inc cnt : got(Min(cnt, 60)) = key
End Sub""")
    check("IR 32: three presses, two buttons", R, "16 168 16")
if part("spi"):
    for s, x, y, k in (("SPI", 19, 21, (23, 40)), ("SPI2", 38, 35, (23, 40))):
        if (x, y) not in there: continue
        for bits in (8, 16, 32): check("%s: 256 items of %d bits sent and received" % (s, bits), basic(H + "Dim integer i, e, v, r\n%s Open 1000000, 0, %d\nFor i = 0 To 255\n v = Int(Rnd * 2 ^ %d) : r = %s(v)\n If r <> v Then Inc e\nNext\nPrint e\n%s Close" % (s, bits, bits, s, s)), "0")
        for m in (1, 2, 3): check("%s: mode %d" % (s, m), basic(H + "Dim integer i, e\n%s Open 1000000, %d, 8\nFor i = 0 To 255\n If %s(i) <> i Then Inc e\nNext\nPrint e\n%s Close" % (s, m, s, s)), "0")
if part("com"):
    if not SER: print("(COM1: the Pi's serial port is not switched on, so it is left out)")
    for b in (1200, 9600, 115200, 921600) if SER else (): check("COM1 at %d: 256 bytes sent and received" % b, basic(H + "Dim integer i, n, e\nOpen \"COM1:%d, 4096\" As #1\nPause 100\nFor i = 0 To 255 : Print #1, Chr$(i); : Next\nPause %d\nn = Loc(#1)\nFor i = 1 To n\n If Asc(Input$(1, #1)) <> i - 1 Then Inc e\nNext\nPrint Str$(n); Str$(e)\nClose #1" % (b, 300 + 2600000 // b)), "2560")
if part("guide") and (16, 11) in there and (12, 13) in there:          # the guide's program: here pin 16 is the button, and pin 13's LED is seen on pin 12
    R = basic(H + "Dim integer i, e\nSetPin 16, DOUT : Pin(16) = 1\nSetPin 12, DIN\nSetPin 11, DIN, PULLUP\nSetPin 13, DOUT\nFor i = 1 To 20\n Pin(16) = i And 1\n Pin(13) = Not Pin(11)\n If Pin(12) = (i And 1) Then Inc e\nNext\nPrint e"); check("the guide's button and LED", R, "0")
done()
