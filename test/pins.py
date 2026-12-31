#!/usr/bin/env python3
"""pins.py [-out] [part ...]: a Raspberry Pi's connector, with nothing connected to it. Without -out no pin is ever driven: the inputs are changed by their
pull resistors alone (Raspberry Pi's own tool pinctrl changes them while MMBasic has the pins). -out: pins are driven too, PWM and lamps' pulses among them.
Parts: in edges ports refuse (without -out), out pwm irq2 lamps soft (with it). Muted, no window."""
import os, re, subprocess, sys, tempfile, threading, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME
GPIO = {3: 2, 5: 3, 7: 4, 8: 14, 10: 15, 11: 17, 12: 18, 13: 27, 15: 22, 16: 23, 18: 24, 19: 10, 21: 9, 22: 25, 23: 11, 24: 8, 26: 7, 27: 0, 28: 1, 29: 5, 31: 6, 32: 12, 33: 13, 35: 19, 36: 16, 37: 26, 38: 20, 40: 21}
UP = (3, 5, 27, 28)                              # (these have resistors of their own to 3.3 V, or an EEPROM's)
a = sys.argv[1:]; OUT = "-out" in a; a = [x for x in a if x != "-out"]; bad = 0
HOME = tempfile.mkdtemp(prefix="mmb4w-pins"); LOG = os.path.join(HOME, "..", "mmbasic.log")
c = Con(port=2471, exe=os.path.join(HERE, "..", EXENAME), home=HOME, args=["-mute", "-local"]); c.read(4)
def pull(pin, p): subprocess.run(["pinctrl", "set", str(GPIO[pin]), p], check=True)
def basic(text, t=20, during=None):
    open(os.path.join(HOME, "t.bas"), "w", newline="\r\n").write(text); c.send('RUN "t.bas"\r')
    if during: th = threading.Thread(target=during); th.start()
    o = c.read(t)
    if during: th.join()
    return re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", o).replace("\r\n", "\n").split("\n", 1)[-1].rsplit("\n>", 1)[0].strip()
def check(name, got, want):
    global bad
    ok = re.fullmatch(want, got) is not None; bad += not ok
    print("%-46s %s" % (name, "ok" if ok else "WRONG " + repr(got[-500:]) + " wanted " + want), flush=True)
def part(n): return n in a if a else True

if part("in"):
    L = [p for p in GPIO if p not in UP]
    o = basic("Dim integer i, p\nFor i = 1 To %d\n Read p\n SetPin p, DIN, PULLUP : Pause 1 : Print p; Pin(p);\n SetPin p, DIN, PULLDOWN : Pause 1 : Print Pin(p);\n SetPin p, OFF\n Print\nNext\nData %s\n" % (len(L), ",".join(map(str, L))))
    R = {int(l.split()[0]): l.split()[1:] for l in o.split("\n") if len(l.split()) == 3}
    held = [p for p in L if R.get(p) != ["1", "0"]]
    check("every input follows its pull, up and down", "all" if not held else ",".join("%d:%s" % (p, R.get(p)) for p in held), "all")
    check("pins 3 and 5 are held up by the Pi", basic("SetPin 3, DIN\nSetPin 5, DIN\nPause 1\nPrint Pin(3); Pin(5)"), " *1 +1")
    check("a pin is given back as it was", subprocess.run(["pinctrl", "get", "17"], capture_output=True, text=True).stdout.strip(), r"17: (ip|no)\s+pd \|.*")
    check("the time of a read, in us (under 5)", basic("Dim integer i, n\nDim float t\nSetPin 11, DIN, PULLDOWN\nTimer = 0\nFor i = 1 To 20000 : n = n + Pin(11) : Next\nt = Timer\nPrint n; t / 20 < 5"), " *0 +1")
if part("refuse"):
    for l, w in (("SetPin 41, DIN", ".*Pin 41.*|.*Invalid.*"), ("SetPin 7, AIN", ".*Invalid.*"), ("SetPin 1, DIN", ".*(Invalid|not|Pin 1).*")): check(l + " is refused", basic("On Error Skip\n" + l + "\nPrint MM.ErrMsg$"), w)
    p = subprocess.Popen(["gpiomon", "-c", "gpiochip0", "26"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(.5)
    check("a pin another program has", basic("On Error Skip\nSetPin 37, DIN\nPrint MM.ErrMsg$"), ".*37.*in use.*gpiomon.*"); p.kill(); p.wait(); time.sleep(.2)
    check("and when it has gone", basic("SetPin 37, DIN, PULLUP\nPause 1\nPrint Pin(37)"), " *1")
if part("edges"):
    def ten(pin): 
        def f():
            time.sleep(1)
            for i in range(10): pull(pin, "pu"); time.sleep(.01); pull(pin, "pd"); time.sleep(.01)
        return f
    for p in (7, 13, 15, 24, 18): check("pin %d counts ten" % p, basic("SetPin %d, CIN\nPause 2500\nPrint Pin(%d)" % (p, p), during=ten(p)), " *10")
    for k, w in (("INTH", 10), ("INTL", 10), ("INTB", 20)):
        check("%s on pin 11, ten pulses" % k, basic("Dim integer n\nSetPin 11, %s, hit, PULLDOWN\nTimer = 0\nDo While Timer < 2500 : Loop\nPrint n\nEnd\nSub hit\n Inc n\nEnd Sub" % k, during=ten(11)), " *%d" % w)
    check("the same while it is in a PAUSE", basic("Dim integer n\nSetPin 16, INTB, hit, PULLDOWN\nPause 2500\nPrint n\nEnd\nSub hit\n Inc n\nEnd Sub", during=ten(16)), " *20")
    check("an interrupt costs a statement under 0.6 us", basic("Dim integer i\nDim float t, u\nTimer = 0\nFor i = 1 To 200000 : Next\nt = Timer\nSetPin 11, INTH, hit, PULLDOWN\nTimer = 0\nFor i = 1 To 200000 : Next\nu = Timer\nPrint (u - t) / 200 < .6\nEnd\nSub hit\nEnd Sub"), " *1")
    def fifty():
        time.sleep(1); t = time.time()
        for i in range(40):
            pull(7, "pu"); time.sleep(max(0, t + i * .05 + .025 - time.time())); pull(7, "pd"); time.sleep(max(0, t + i * .05 + .05 - time.time()))
    check("20 Hz, its period", basic("SetPin 7, PIN\nPause 2200\nPrint Pin(7) > 45 And Pin(7) < 55", during=fifty), " *1")
if part("ports"):
    check("PORT of eight inputs", basic("Dim integer i\nFor i = 1 To 4 : SetPin Choice(i=1,11,Choice(i=2,12,Choice(i=3,13,15))), DIN, PULLUP : Next\nPause 1\nPrint Port(11,3,15,1)"), " *15")
if part("temp"): check("PIN(\"TEMP\") is this computer's", basic("Print Pin(\"TEMP\") > 20 And Pin(\"TEMP\") < 95"), " *1")
c.close(); L = open(LOG, errors="replace").read()
if "fault" in L: print("WRONG: a fault in the log"); bad += 1
print("%d wrong" % bad); sys.exit(1 if bad else 0)
