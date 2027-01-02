#!/usr/bin/env python3
"""pins.py [-out] [part ...]: a Raspberry Pi's connector, with nothing connected to it. Without -out no pin is ever driven: the inputs are changed by their
pull resistors alone (Raspberry Pi's own tool pinctrl changes them while MMBasic has the pins). -out: pins are driven too, PWM and lamps' pulses among them.
linux: Linux's own I2C, SPI and serial port, those that are switched on (until the next restart: sudo dtparam i2c_arm=on, spi=on, uart0=on); what is received comes by their own loop-backs.
Parts: in edges ports refuse (without -out), out pwm irq2 lamps soft (with it); shapes: the
pulses as a spare pulse machine of the Pi 5 records them (piocap.c). Muted, no window."""
import os, re, subprocess, sys, tempfile, threading, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME
GPIO = {3: 2, 5: 3, 7: 4, 8: 14, 10: 15, 11: 17, 12: 18, 13: 27, 15: 22, 16: 23, 18: 24, 19: 10, 21: 9, 22: 25, 23: 11, 24: 8, 26: 7, 27: 0, 28: 1, 29: 5, 31: 6, 32: 12, 33: 13, 35: 19, 36: 16, 37: 26, 38: 20, 40: 21}
PI5 = "Pi 5" in open("/proc/device-tree/model").read()
SER = "/dev/ttyAMA0" if PI5 else os.path.realpath("/dev/serial0")     # the connector's serial port: on a Pi 4 the small one, ttyS0, unless Bluetooth is off
ON = ([3, 5] if os.path.exists("/dev/i2c-1") else []) + ([19, 21, 23, 24, 26] if os.path.exists("/dev/spidev0.0") else []) + ([8, 10] if os.path.exists(SER) else [])        # what Linux has for its own I2C, SPI and serial port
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
    L = [p for p in GPIO if p not in UP and p not in ON]
    o = basic("Dim integer i, p\nFor i = 1 To %d\n Read p\n SetPin p, DIN, PULLUP : Pause 1 : Print p; Pin(p);\n SetPin p, DIN, PULLDOWN : Pause 1 : Print Pin(p);\n SetPin p, OFF\n Print\nNext\nData %s\n" % (len(L), ",".join(map(str, L))))
    R = {int(l.split()[0]): l.split()[1:] for l in o.split("\n") if len(l.split()) == 3}
    held = [p for p in L if R.get(p) != ["1", "0"]]
    check("every input follows its pull, up and down", "all" if not held else ",".join("%d:%s" % (p, R.get(p)) for p in held), "all")
    if 3 not in ON: check("pins 3 and 5 are held up by the Pi", basic("SetPin 3, DIN\nSetPin 5, DIN\nPause 1\nPrint Pin(3); Pin(5)"), " *1 +1")
    check("a pin is given back as it was", subprocess.run(["pinctrl", "get", "17"], capture_output=True, text=True).stdout.strip(), r"17: (ip|no)\s+(pd|--) \|.*")
    check("the time of a read, in us (under 5)", basic("Dim integer i, n\nDim float t\nSetPin 11, DIN, PULLDOWN\nTimer = 0\nFor i = 1 To 20000 : n = n + Pin(11) : Next\nt = Timer\nPrint n; t / 20 < 5"), " *0 +1")
if part("refuse"):
    for l, w in (("SetPin 41, DIN", ".*Pin 41.*|.*Invalid.*"), ("SetPin 7, AIN", ".*Invalid.*"), ("SetPin 1, DIN", ".*(Invalid|not|Pin 1).*")): check(l + " is refused", basic("On Error Skip\n" + l + "\nPrint MM.ErrMsg$"), w)
    NEW = b"-c, --chip" in subprocess.run(["gpiomon", "--help"], capture_output=True).stdout          # (libgpiod 2; Bookworm's 1.6 has no -c)
    p = subprocess.Popen(["gpiomon"] + ["-c"] * NEW + ["gpiochip0", "26"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(.5)
    check("a pin another program has", basic("On Error Skip\nSetPin 37, DIN\nPrint MM.ErrMsg$"), ".*37.*in use.*gpiomon.*"); p.kill(); p.wait(); time.sleep(.2)
    check("and when it has gone", basic("SetPin 37, DIN, PULLUP\nPause 1\nPrint Pin(37)"), " *1")
if part("edges"):
    def ten(pin): 
        def f():
            time.sleep(1)
            for i in range(10): pull(pin, "pu"); time.sleep(.01); pull(pin, "pd"); time.sleep(.01)
        return f
    for p in (7, 13, 15, 24, 18):
        if p not in ON: check("pin %d counts ten" % p, basic("SetPin %d, CIN\nPause 2500\nPrint Pin(%d)" % (p, p), during=ten(p)), " *10")
    for k, w in (("INTH", 10), ("INTL", 10), ("INTB", 20)):
        check("%s on pin 11, ten pulses" % k, basic("Dim integer n\nSetPin 11, %s, hit, PULLDOWN\nTimer = 0\nDo While Timer < 2500 : Loop\nPrint n\nEnd\nSub hit\n Inc n\nEnd Sub" % k, during=ten(11)), " *%d" % w)
    check("the same while it is in a PAUSE", basic("Dim integer n\nSetPin 16, INTB, hit, PULLDOWN\nPause 2500\nPrint n\nEnd\nSub hit\n Inc n\nEnd Sub", during=ten(16)), " *20")
    MOST = ".6" if PI5 or "Pi 4" in open("/proc/device-tree/model").read() else "3"; check("an interrupt costs a statement under %s us" % MOST, basic("Dim integer i\nDim float t, u\nTimer = 0\nFor i = 1 To 200000 : Next\nt = Timer\nSetPin 11, INTH, hit, PULLDOWN\nTimer = 0\nFor i = 1 To 200000 : Next\nu = Timer\nPrint (u - t) / 200 < " + MOST + "\nEnd\nSub hit\nEnd Sub"), " *1")
    def fifty():
        time.sleep(1); t = time.time()
        for i in range(40):
            pull(7, "pu"); time.sleep(max(0, t + i * .05 + .025 - time.time())); pull(7, "pd"); time.sleep(max(0, t + i * .05 + .05 - time.time()))
    check("20 Hz, its period", basic("SetPin 7, PIN\nPause 2200\nPrint Pin(7) > 45 And Pin(7) < 55", during=fifty), " *1")
if part("ports"):
    check("PORT of eight inputs", basic("Dim integer i\nFor i = 1 To 4 : SetPin Choice(i=1,11,Choice(i=2,12,Choice(i=3,13,15))), DIN, PULLUP : Next\nPause 1\nPrint Port(11,3,15,1)"), " *15")
if part("temp"): check("PIN(\"TEMP\") is this computer's", basic("Print Pin(\"TEMP\") > 20 And Pin(\"TEMP\") < 95"), " *1")
if OUT:                                          # ---- from here pins are driven: nothing may be connected
    import mmap, struct
    def levels(): return {int(l.split(":")[0]): (l.split(":")[1].split()[0], "hi" in l.split("//")[0]) for l in subprocess.run(["pinctrl", "get"] + [",".join(str(g) for g in GPIO.values())], capture_output=True, text=True).stdout.split("\n") if ":" in l}
    F = os.open("/dev/gpiomem0" if PI5 else "/dev/gpiomem", os.O_RDONLY | os.O_SYNC); M = mmap.mmap(F, 0x30000 if PI5 else 4096, prot=mmap.PROT_READ); AT = 0x10008 if PI5 else 0x34
    def level(g): return struct.unpack_from("<I", M, AT)[0] >> g & 1             # (the lines as they are)
    def shape(pin, secs=1.0):                    # its changes a second, and the part of the time it is high
        g = GPIO[pin]; t = time.perf_counter(); n = up = ch = 0; was = level(g)
        while time.perf_counter() - t < secs: v = level(g); n += 1; up += v; ch += v and not was; was = v
        return ch / secs, 100 * up / n
    D = [p for p in GPIO if p not in UP and p not in ON]
if OUT and part("out"):
    seen = []
    def look(): 
        time.sleep(.6); seen.append(levels()); time.sleep(1); seen.append(levels()); time.sleep(1); seen.append(levels())
    basic("Dim integer i, k, p(%d) = (%s)\nFor i = 0 To %d : SetPin p(i), DOUT : Pin(p(i)) = 1 : Next\nPause 1000\nFor i = 0 To %d : Pin(p(i)) = 0 : Next\nPause 1000\nFor i = 0 To %d : Pin(p(i)) = i And 1 : Next\nPause 1000" % (len(D) - 1, ",".join(map(str, D)), len(D) - 1, len(D) - 1, len(D) - 1), during=look)
    for k, w in enumerate((lambda i: 1, lambda i: 0, lambda i: i & 1)): b = [p for i, p in enumerate(D) if seen[k][GPIO[p]] != ("op", bool(w(i)))]; check("every output %s" % ("high", "low", "one after another")[k], str(b), r"\[\]")
    basic("Print 1"); check("a new program finds them inputs again", str([p for p in D if levels()[GPIO[p]][0] == "op"]), r"\[\]")
    check("open drain: up by its pull, and down", basic("SetPin 11, OOUT\nPin(11) = 1 : Pause 1000 : Print Pin(11);\nPin(11) = 0 : Pause 2 : Print Pin(11)", during=lambda: (time.sleep(.5), pull(11, "pu"))), " *1 +0")
    check("the time of a write, in us (under 6)", basic("Dim integer i\nDim float t\nSetPin 11, DOUT\nTimer = 0\nFor i = 1 To 20000 : Pin(11) = i And 1 : Next\nt = Timer\nPrint t / 20 < 6"), " *1")
    got = []
    def pu(): time.sleep(1.1); got.append(shape(11, .9))
    basic("SetPin 11, DOUT\nPause 1100\nPulse 11, 500\nPause 1000", during=pu); check("PULSE of 500 ms", "%.0f" % got[0][1], "4[5-9]|5[0-7]")
if OUT and part("pwm"):
    got = {}
    def pw():
        time.sleep(1)
        for p in (12, 22, 29, 36, 31): got[p] = shape(p, .6)
    basic("PWM 1, 500, 25, 50, 75\nPWM 2, 2000, 10, 90\nPause 5000", during=pw)
    for p, f, d in ((12, 500, 25), (22, 500, 50), (29, 500, 75), (36, 2000, 10), (31, 2000, 90)):
        check("PWM pin %d: %d Hz, %d %%" % (p, f, d), "ok" if abs(got[p][0] - f) < f * .04 + 2 and abs(got[p][1] - d) < 2 else "%.0f Hz %.1f %%" % got[p], "ok")
    if PI5:
     def p2(): time.sleep(1); got[0] = [shape(12, .3)]; time.sleep(.8); got[0].append(shape(12, .3)); time.sleep(.65); got[0].append(shape(12, .3)); time.sleep(1.1); got[0].append(shape(12, .3))
     basic("PWM 1, 100000, 30\nPause 1500\nPWM 1, 100000, 100\nPause 1000\nPWM 1, 100000, 0\nPause 1000\nPWM 1, 1000000, 60\nPause 1500\nPWM 1, STOP", during=p2)
     for k, (n, d) in enumerate((("100 kHz, 30 %", 30), ("100 %", 100), ("0 %", 0), ("1 MHz, 60 %", 60))): check("PWM " + n, "ok" if abs(got[0][k][1] - d) < 3 else "%.1f %%" % got[0][k][1], "ok")
    if not PI5: basic("PWM 1, 500, 25\nPause 50\nPWM 1, STOP")
    check("and then an input again", levels()[18][0], "ip|no|a.")
    def sv(): time.sleep(1); got[1] = shape(36, .5)
    basic("Servo 2, 1.5\nPause 2500", during=sv); check("SERVO: 50 Hz, 1.5 ms", "ok" if abs(got[1][0] - 50) < 4 and abs(got[1][1] - 7.5) < 1 else "%.0f Hz %.2f %%" % got[1], "ok")
if OUT and PI5 and part("lamps"):
    check("512 WS2812 lamps in 15 ms", basic("Dim integer a(511)\nDim float t\nTimer = 0\nBitbang WS2812 O, 11, 512, a()\nt = Timer\nPrint t; t > 14 And t < 25"), ".* 1")
if OUT and part("spi"):
    for u, w in (("pu", 255), ("pd", 0)):
        def m(): time.sleep(.8); pull(21, u)
        check("SPI reads its input pulled %s" % u, basic("Dim integer v\nSPI Open 100000, 0, 8\nPause 1500\nv = SPI(&h55)\nPrint v\nSPI Close", during=m), " *%d" % w)
    check("SPI's speed, 1000 bytes at 100 kHz", basic("Dim integer a(999)\nDim float t\nSPI Open 100000, 0, 8\nTimer = 0\nSPI Write 1000, a()\nt = Timer\nSPI Close\nPrint t > 75 And t < 100"), " *1")
if OUT and part("i2c"):
    check("I2C: no answer from an address", basic("I2C Open 100, 100\nI2C Write &h51, 0, 1, 0\nPrint MM.I2C\nI2C Close"), " *1")
if OUT and part("onewire"):
    check("one-wire: nobody there", basic("SetPin 11, OFF\nOneWire Reset 11\nPrint MM.OneWire"), " *0")
    check("a DS18B20 that is not there", basic("Print TEMPR(11)"), " *1000")
if OUT and PI5 and part("shapes"):
    CAP = os.path.join(HOME, "piocap"); subprocess.run(["gcc", "-O2", "-o", CAP, os.path.join(HERE, "piocap.c")], check=True)
    def cap(pin, *a): return subprocess.run([CAP, str(GPIO[pin])] + [str(x) for x in a], capture_output=True, text=True).stdout.strip()
    def shoot(text, *shots, up=0):               # the program, and what was recorded: (at so many seconds, pin, piocap's figures ...); up: a pin to be held up before each
        r = []
        def f():
            t = time.time()
            for at, pin, *a in shots:
                time.sleep(max(0, t + at - time.time()))
                if up: pull(up, "pu")
                r.append(cap(pin, *a))
        basic(text, during=f); return r
    def near(g, w, by): return "ok" if len(g) >= len(w) and all(abs(x - y) <= by for x, y in zip(g, w)) else str(g)
    def ns(l): return [int(x) for x in l.split()] if re.fullmatch(r"[\d ]+", l) else [0]
    g = shoot("PWM 1, 1000000, 60\nPause 900\nPWM 1, 100000, 30\nPause 900", (.5, 12, 1), (1.4, 12, 10))
    check("1 MHz, 60 %: 600 and 400 ns", near(ns(g[0]), [600, 400], 20), "ok"); check("100 kHz, 30 %: 3 and 7 us", near(ns(g[1]), [3000, 7000], 100), "ok")
    Z = [int(b) for b in "101001011"]            # the lamps' first bits, green &hA5 and red &hF0; each type's times as the CMM2's (a 0's low time is a little longer)
    for k, one, zero in (("O", (650, 550), (300, 900)), ("B", (750, 400), (350, 800)), ("S", (550, 550), (250, 850)), ("W", (600, 600), (300, 900))):
        g = shoot("Dim integer i, a(1) = (&hF0A500, 0)\nFor i = 1 To 160 : Bitbang WS2812 %s, 11, 1, a(0) : Pause 5 : Next" % k, (.5, 11, 10))
        check("WS2812 %s: each bit's times" % k, near(ns(g[0]), sum((list(one if b else zero) for b in Z), []), 60), "ok")
    for bus, at in (("SPI", 21), ("SPI2", 35)):
      for m in range(4):                           # (three shots: one may begin in the middle of a byte)
          rise = m in (0, 3); got = []
          for l in shoot("# Open 200000, %d, 8\nTimer = 0\nDo While Timer < 900 : # Write 1, &hA5 : Pause 2 : Loop\n# Close".replace("#", bus) % m, *((t, at, 100, 3, 3) for t in (.3, .5, .7))):
              d = [int(x) for x in l]; b = [d[i] >> 1 & 1 for i in range(len(d)) if (d[i] >> 2 & 1) == rise and (d[i - 1] >> 2 & 1 if i else 0) != rise]
              got.append("".join(map(str, b)))
          check("%s mode %d: &hA5 at the clock's %s" % (bus, m, "rise" if rise else "fall"), " ".join(got), ".*1?0100101.*")
    for bus, at in (("I2C", 3), ("I2C2", 27)):
      got = []
      for l in shoot("# Open 100, 100\nTimer = 0\nDo While Timer < 1200 : # Write &h51, 0, 1, &h3C : Pause 2 : Loop\n# Close".replace("#", bus), *((t, at, 300, 2, -1) for t in (.3, .5, .7, .9))):
          d = [int(x) for x in l]; got.append(("S" if d and d[0] == 2 else "-") + "".join(str(d[i] & 1) for i in range(1, len(d)) if d[i] & 2 and not d[i - 1] & 2))
      check(bus + ": start, address &h51, no answer, stop", " ".join(got), ".*S1010001010.*")
    L = [x[1] / 1000 if len(x) > 1 else 0 for x in map(ns, shoot("Dim integer i, a(250), b(250)\nFor i = 0 To 250 : a(i) = 255 : Next\nTimer = 0\nDo While Timer < 1000 : OneWire Read 11, 0, 240, b() : Loop\nTimer = 0\nDo While Timer < 1000 : OneWire Write 11, 0, 240, a() : Loop", *((t, 11, 100) for t in (.4, .6, .8, 1.5, 1.7, 1.9)), up=11))]
    check("one-wire: a read's low time, 1 to 9 us", "ok" if 1 <= sorted(L[:3])[1] < 9 else str(L), "ok"); check("one-wire: a 1's low time, 1 to 13 us", "ok" if 1 <= sorted(L[3:])[1] < 13 else str(L), "ok"); print("    (us: %s)" % L)
if OUT and part("linux"):
    import fcntl, termios
    for p in ON:
        if p not in (24, 26): check("pin %d is Linux's" % p, basic("On Error Skip\nSetPin %d, DIN\nPrint MM.ErrMsg$" % p), "Pin %d: Linux has it for .*" % p)
    if 8 in ON and "ttyAMA" not in SER: print("    (%s cannot join its two lines inside the chip: COM1 needs a wire from pin 8 to 10)" % SER)
    elif 8 in ON:
        LOOP = "import fcntl, os, struct, termios\nd = os.open('" + SER + "', os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)\nfor k in (termios.TIOCMBIC, termios.TIOCMBIS): fcntl.ioctl(d, k, struct.pack('I', 0x8000))"
        def line(): time.sleep(.4); subprocess.run(["sudo", "-n", sys.executable, "-c", LOOP], check=True)       # its sending joined to its receiving inside the chip, while MMBasic has it (sudo: no one else may open it then)
        for b in (9600, 115200, 921600):
            check("COM1 at %d, sent and received" % b, basic("Dim integer i, n, e\nOpen \"COM1:%d, 4096\" As #1\nPause 900\nFor i = 0 To 255 : Print #1, Chr$(i); : Next\nPause 400\nn = Loc(#1)\nFor i = 0 To 255 : If Asc(Input$(1, #1)) <> i Then Inc e\nNext\nPrint n; e\nClose #1" % b, during=line), " *256 +0")
        check("COM1's interrupt", basic("Dim integer n\nOpen \"COM1:115200, 256, hit, 10\" As #1\nPause 900\nPrint #1, String$(10, 65);\nPause 100\nPrint n\nEnd\nSub hit\n Inc n, Len(Input$(99, #1))\nEnd Sub", during=line), " *10")
        d = os.open(SER, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK); fcntl.ioctl(d, termios.TIOCMBIC, struct.pack("I", 0x8000)); os.close(d)
    if 19 in ON:
        def spimode(m): d = os.open("/dev/spidev0.0", os.O_RDWR); fcntl.ioctl(d, 0x40046b05, struct.pack("I", m)); os.close(d)
        for b, v in ((8, "A5"), (16, "A53C"), (24, "123456"), (32, "DEADBEEF")): check("SPI, %d bits sent and received" % b, basic("SPI Open 10000000, 0, %d\nPause 700\nPrint Hex$(SPI(&h%s))\nSPI Close" % (b, v), during=lambda: (time.sleep(.4), spimode(0x20))), v)
        check("SPI at 25 MHz: 4096 bytes in under 2 ms", basic("Dim integer a(4095)\nDim float t\nSPI Open 25000000, 0, 8\nTimer = 0\nSPI Write 4096, a()\nt = Timer\nPrint t < 2\nSPI Close"), " *1")
        G = [] 
        def sel(*at):
            def f():
                t = time.time(); G.clear()
                for x in at: time.sleep(max(0, t + x - time.time())); G.append("%d%d" % (level(8), level(7)))
            return f
        basic("SetPin 24, DOUT : SetPin 26, DOUT : Pin(24) = 1 : Pin(26) = 1\nSPI Open 1000000, 0, 8\nPause 600\nPin(24) = 0 : SPI Write 1, 5 : Pause 600\nPin(24) = 1 : Pin(26) = 0 : SPI Write 1, 5 : Pause 600\nPin(26) = 1 : Pause 600\nSPI Close", during=sel(.3, .9, 1.5, 2.1))
        check("pins 24 and 26 select, and stay while it sends", " ".join(G), "11 01 10 11")
        check("nothing is sent with both used and both high", basic("SetPin 24, DOUT : SetPin 26, DOUT : Pin(24) = 1 : Pin(26) = 1\nSPI Open 1000000, 0, 8\nOn Error Skip\nSPI Write 1, 5\nPrint MM.ErrMsg$"), "SPI: Linux's needs pin 24 or 26 low.*")
        check("pin 24 as an input is refused", basic("On Error Skip\nSetPin 24, DIN\nPrint MM.ErrMsg$"), "Pin 24: .*only DOUT.*")
        check("the time of a select, in us (under 15)", basic("Dim integer i\nDim float t\nSetPin 24, DOUT\nTimer = 0\nFor i = 1 To 5000 : Pin(24) = i And 1 : Next\nt = Timer\nPrint t / 5 < 15"), " *1")
if OUT and PI5 and part("linuxshapes"):
    CAP = os.path.join(HOME, "piocap"); subprocess.run(["gcc", "-O2", "-o", CAP, os.path.join(HERE, "piocap.c")], check=True)
    for m in (3, 0, 2, 1):                       # the first byte after SPI OPEN, from the fall of pin 24: digits of pin 26, 24, 21, 19, 23 (the clock) from the lowest
        r = []
        basic("SetPin 24, DOUT : Pin(24) = 1\nSPI Open 200000, %d, 8\nPause 900\nPin(24) = 0 : SPI Write 1, &hA5 : Pin(24) = 1\nPause 300\nSPI Close" % m, during=lambda: (time.sleep(.3), r.append(subprocess.run([CAP, "7", "350", "5", "-2"], capture_output=True, text=True).stdout.strip())))
        d = [ord(x) - 48 for x in r[0]]; rise = m in (0, 3); low = [x for x in d if not x & 2]; b = "".join(str(low[i] >> 3 & 1) for i in range(1, len(low)) if (low[i] >> 4 & 1) == rise and (low[i - 1] >> 4 & 1) != rise)
        check("SPI mode %d, its first byte: &hA5 and no more" % m, b + (" clock at rest wrong" if low and low[0] >> 4 & 1 != m >> 1 else "") + ("" if d and d[-1] & 2 else " (still low at the end)"), "10100101( .still low at the end.)?")
if OUT and part("quit"):
    basic("SetPin 11, DOUT : Pin(11) = 1\nSetPin 37, DOUT : Pin(37) = 0\nPWM 1, 1000, 50, 50\nPWM 2, 1000, 50, 50\nSPI Open 100000, 0, 8"); L = levels(); b = [p for p in D if L[GPIO[p]][0] not in ("ip", "no")]
    c.send("QUIT\r"); time.sleep(1); L = levels(); check("QUIT: inputs again (%d were not)" % len(b), str([p for p in D if L[GPIO[p]][0] not in ("ip", "no")]), r"\[\]")
c.send("QUIT\r"); time.sleep(.5); c.close(); L = open(LOG, errors="replace").read()
if "fault" in L: print("WRONG: a fault in the log"); bad += 1
print("%d wrong" % bad); sys.exit(1 if bad else 0)
