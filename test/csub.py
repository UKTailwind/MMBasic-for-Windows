#!/usr/bin/env python3
"""csub.py [-x exe] [-p port] [group ...]: CSUBs in MMBasic for Windows. The CSUBs are csub_arm.c, built here by WSL's arm-none-eabi-gcc for a CMM2 and as a PicoMite's; each
BASIC program compares what they find with what MMBasic says. All the tables' entries, in a program, in an included file, in the library and with OPTION MEMORY LARGE; interrupts,
threads, BASIC called from a CSUB, a drawing function replaced; every way to go wrong gives a BASIC error and the prompt; and nothing is written into flash.bin."""
import hashlib, os, re, shutil, struct, subprocess, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); sys.path.insert(0, os.path.join(ROOT, "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME, WSL, wsl, drive
a = sys.argv[1:]
def opt(n, d):
    if n not in a: return d
    i = a.index(n); v = a[i + 1]; del a[i:i + 2]; return v
EXE = opt("-x", os.path.join(ROOT, EXENAME)); PORT = int(opt("-p", "2499")); bad = 0; right = 0
TMP = tempfile.mkdtemp(prefix="mmb4w-csub"); 

# ---- the CSUBs: the whole of the code in each record, and where in it the routine starts
SH = """cd "%s"; T="%s"
F="-mthumb -ffreestanding -fpie -mpic-data-is-text-relative -msingle-pic-base -nostdlib -w -O2 -falign-functions=4 -Wl,-T,$T/link.ld"
arm-none-eabi-gcc $F -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard -I../core/Inc csub_arm.c -o /tmp/csub_m7.elf -lgcc || exit 1
arm-none-eabi-gcc $F -mcpu=cortex-m0plus csub_arm.c -o /tmp/csub_m0.elf -lgcc || exit 1
for k in m7 m0; do arm-none-eabi-objcopy -O binary /tmp/csub_$k.elf $T/$k.bin; arm-none-eabi-nm /tmp/csub_$k.elf > $T/$k.sym; rm /tmp/csub_$k.elf; done
""" % (wsl(HERE), wsl(TMP))
open(os.path.join(TMP, "link.ld"), "w", newline="\n").write("SECTIONS { . = 0; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } ASSERT(SIZEOF(.data) == 0, \"a CSUB has no variables\") /DISCARD/ : { *(.ARM.*) *(.comment) *(.bss*) } }\n")
open(os.path.join(TMP, "go.sh"), "w", newline="\n").write(SH)
KEPT = os.path.join(HERE, "native-linux", "csub"); WANT = [k + e for k in ("m7", "m0") for e in (".bin", ".sym")]; KEY = hashlib.md5(open(os.path.join(HERE, "csub_arm.c"), "rb").read().replace(b"\r", b"")).hexdigest()
if os.name != "nt" and not shutil.which("arm-none-eabi-gcc"):           # (the Pi has no such compiler: what a run on the PC kept, if it is of this csub_arm.c)
    if not os.path.exists(KEPT + "/" + KEY): sys.exit("no arm-none-eabi-gcc here, and none of its work in " + KEPT)
    for f in WANT: shutil.copy(os.path.join(KEPT, f), TMP)
else:
    r = subprocess.run(WSL + ["bash", wsl(TMP) + "/go.sh"], capture_output=True, text=True)
    if r.returncode: sys.exit(r.stdout + r.stderr)
    if os.name != "nt":
        shutil.rmtree(KEPT, ignore_errors=True); os.makedirs(KEPT); open(KEPT + "/" + KEY, "w").close()
        for f in WANT: shutil.copy(os.path.join(TMP, f), KEPT)
code, sym = {}, {}
for k in ("m7", "m0"):
    b = open(os.path.join(TMP, k + ".bin"), "rb").read(); b += b"\0" * (-len(b) % 4); code[k] = struct.unpack("<%dI" % (len(b) // 4), b)
    sym[k] = {l.split()[2]: int(l.split()[0], 16) for l in open(os.path.join(TMP, k + ".sym")) if len(l.split()) == 3}
def csub(k, name, types, basic=None):
    w = sym[k][name]; assert not w & 3, name
    return "CSUB %s %s\n  %08X\n%s\nEnd CSUB\n" % (basic or name, types, w // 4, "\n".join("  " + " ".join("%08X" % x for x in code[k][i:i + 8]) for i in range(0, len(code[k]), 8)))

class Board:
    def __init__(s, *args):
        s.home = tempfile.mkdtemp(prefix="home", dir=TMP); s.args = list(args); s.start()
    def start(s):
        s.c = Con(port=PORT, exe=EXE, home=s.home, args=["-mute", "-local"] + s.args); s.c.read(4)
    def put(s, name, text): open(os.path.join(s.home, name), "w", newline="\r\n").write(text)
    def cmd(s, line, t=10): s.c.s.sendall((line + "\r").encode()); return s.text(s.c.read(t))
    def text(s, r): return re.sub(r"\x1b(\[[0-9;?]*[a-zA-Z]|[78])", "", r).replace("\r", "")
    def run(s, name, text, t=15): s.put(name, text); return s.cmd('RUN "%s"' % name, t)
    def end(s):
        s.c.p.kill(); s.c.p.wait(); s.c.s.close(); L = open(os.path.join(TMP, "mmbasic.log"), errors="replace").read(); check("no fault of MMBasic's own", "reset" in L and "fault" not in L, L[-600:])
def check(what, ok, more=""):
    global bad, right
    if ok: right += 1
    else: bad += 1; print("FAIL %s %s" % (what, more))
def judge(what, out, n):
    """a program's own checks: n of them right, none wrong"""
    ok = len(re.findall(r"^ok ", out, re.M)); check(what, ok == n and "FAIL" not in out and "Error" not in out, "%d of %d right\n%s" % (ok, n, "\n".join(l for l in out.split("\n") if not l.startswith("ok "))))
HEAD = """Option Explicit
Option Default None
Dim integer nok
Sub Is n$, got As integer, want As integer
  If want>>24=15 Then want=want And &HFFFFFF           ' (a colour: what PIXEL says has no opacity)
  If got=want Then
    Print "ok ";n$
  Else
    Print "FAIL ";n$;got;" for";want
  EndIf
End Sub
"""

TABLE = HEAD + """Dim integer r(63), marker%=-987654321, i
Page Write 0                            ' (without one, MMBasic has not put the page's address where a CSUB finds it)
Dim string s$, o$, n$
s$="hello, world"
r(0)=MM.Info(MAX VARS)
table r(), s$, o$, n$
Is "IDiv",r(0),-3 : Is "IMod",r(1),-2 : Is "IDiv 0",r(2),0 : Is "IMod 0",r(3),-17
Is "LMul",r(4),-123456789012000 : Is "LDiv",r(5),-123456789 : Is "LMod",r(6),-12 : Is "LDiv 0",r(7),0
Is "LShl",r(8),-25769803776 : Is "LAsr",r(9),-241126542 : Is "LLsr",r(10),(-123456789012)>>9
Is "memcpy",r(11),0 : Is "memset",r(12),1 : Is "Mstrcmp",Sgn(r(13)),Choice("hello, world"<"hxxxo, world",1,-1) : Is "memmove",r(14)+r(15),2
Is "strings",o$="helldHELLO, WORLDellz----",1
If o$<>"helldHELLO, WORLDellz----" Then Print o$
Is "StrInstr",r(16),0 : Is "StrInstr 2",r(17),Instr(s$,Mid$(s$,4,1))
Is "IntToStr",n$="-123456789012",1 : Is "StrVal",r(19),-123456789012
Is "TimerSet",Timer>4999 And Timer<5500,1
Is "HRes",r(20),MM.HRes : Is "VRes",r(21),MM.VRes : Is "varcnt",r(22)>5,1 : Is "WritePage",r(24),MM.Info(WRITE PAGE ADDRESS)
Is "Option",Peek(BYTE r(23)+1)=2 Or Peek(BYTE r(23)+1)=4 Or Peek(BYTE r(23)+1)=8,1
Is "ProgMemory",r(27)>&H1000000,1 : Is "FontTable",r(28),MM.Info(FONTWIDTH) : Is "FontTable 2",r(29),MM.Info(FONTHEIGHT)
Is "slotrec",r(30),marker%
Is "GetMemory",r(31),1 : Is "GetTempMemory",r(32),1 : Is "uSec and timer",r(33)>=3000 And r(33)<30000,1 : Is "NoBuffer",r(34),0 : Is "getConsole",r(37),-1
Print "done"
End
"""
NTABLE = TABLE.count("Is \"")
DRAWS = HEAD + """Mode 1,16
CLS
draws 0
Is "rectangle",Pixel(410,10),RGB(red) : Is "rectangle 2",Pixel(429,19),RGB(red) : Is "outside",Pixel(430,20),0
Is "bitmap",Pixel(440,10),RGB(green) : Is "bitmap 2",Pixel(442,10),RGB(blue) : Is "bitmap 3",Pixel(455,13),RGB(green)
Is "line",Pixel(410,40)=(RGB(white) And &HFFFFFF) And Pixel(460,40)=(RGB(white) And &HFFFFFF) And Pixel(461,40)=0,1
Is "triangle",Pixel(500,20)=(RGB(yellow) And &HFFFFFF) And Pixel(505,30)=(RGB(cyan) And &HFFFFFF),1 : Is "pixel",Pixel(405,5),RGB(magenta) : Is "read and draw",Pixel(603,13),RGB(red)
Print "done"
End
"""
NDRAWS = DRAWS.count("Is \"")
OTHER = HEAD + """Dim integer r(7), x(15), i, t
For i=0 To 15 : x(i)=i+1 : Next
sixteen x(0),x(1),x(2),x(3),x(4),x(5),x(6),x(7),x(8),x(9),x(10),x(11),x(12),x(13),x(14),x(15)
For i=1 To 16 : t=t+i*i : Next
Is "16 arguments",x(0),t
probe r()
Is "address 0",r(0),0 : Is "written",r(1),&H12345678 : Is "the flash as it was",r(2),0 : Is "cycles",r(3)>100 And r(4)=1,1 : Is "VTOR",r(5),&H8000000
probe r()
Is "and 0 again",r(0),0
Print "done"
End
"""
CHIP = HEAD + """Dim integer r(7)
Mode 1,16
CLS
Page Write 0
chip r()
Is "DMA2D ends",r(0),1 : Is "its flag",r(1),1 : Is "and off",r(2),0 : Is "its dots",Pixel(700,20)=(RGB(red) And &HFFFFFF) And Pixel(715,23)=(RGB(red) And &HFFFFFF) And Pixel(716,23)=0 And Pixel(700,24)=0,1
Is "the beam",r(3),1 : Is "random numbers",r(4),1 : Is "the core's number",r(5),&HC27 : Is "SysTick",r(6),1
Print "done"
End
"""
EVERY = HEAD + """Dim integer n, k
Mode 1,16
CLS
For k=1 To 2
  n=0
  every k,n
  Timer=0
  Do While Timer<500 : Loop
  every 0,n
  Is "each millisecond",n>=450 And n<=560,1
  If n<450 Or n>560 Then Print n
  t=n : Pause 50
  Is "and off",n,t
Next
Is "drawn in the interrupt",Pixel(705,105),RGB(green)
Print "done"
End
""".replace("Dim integer n, k", "Dim integer n, k, t")
CALLS = HEAD + """Dim integer depth, deepest, n
callback depth,"inner"
Is "BASIC from a CSUB, 6 deep",deepest,6 : Is "and back",depth,0 : Is "all of them",n,6
On Error Skip
callback depth,"fails"
Is "an error in it",MM.Errno<>0,1
Print "done"
End
Sub inner
  Local integer d=depth
  deepest=Max(deepest,depth) : n=n+1
  If depth<6 Then callback depth,"inner"
  If d<>depth Then Print "FAIL depth"
End Sub
Sub fails
  Error "in the SUB"
End Sub
"""
THREADS = HEAD + """Dim integer n=300, a, b, c
Thread Start 1,one
Thread Start 2,two
turns n,c
Do While a<n Or b<n
  Thread Yield
  If Timer>5000 Then Exit Do
Loop
Is "thread 1",a,n : Is "thread 2",b,n : Is "the program",c,n
Print "done"
End
Sub one
  turns n,a
End Sub
Sub two
  turns n,b
End Sub
"""
TAKE = HEAD + """Dim integer was
Mode 1,16
CLS
Colour RGB(white),0
take 1,was
Box 410,10,20,20,0,,RGB(red)
Is "the CSUB draws",Pixel(412,11)=(RGB(red) And &HFFFFFF) And Pixel(412,12)=(RGB(blue) And &HFFFFFF),1
take 0,was
Box 440,10,20,20,0,,RGB(red)
Is "MMBasic draws again",Pixel(442,11)=(RGB(red) And &HFFFFFF) And Pixel(442,12)=(RGB(red) And &HFFFFFF),1
take 1,was
Print "done"
End
"""
OLD = HEAD + """Dim integer r(31), marker%=123456789012
Dim string s$
Dim float f(3)
Mode 1,16
CLS
Page Write 0
r(0)=MM.Info(MAX VARS)
old r(),s$,f()
Is "HRes",r(0),MM.HRes : Is "VRes",r(1),MM.VRes : Is "varcnt",r(2)>2,1 : Is "Option",r(3)>0,1 : Is "WritePage",r(4),MM.Info(WRITE PAGE ADDRESS) : Is "VideoColour",r(5),16
Is "GetPageAddress",r(7) And &HFFFFFFFF,MM.Info(PAGE ADDRESS 0) : Is "IntToStr",s$="-98765432109",1 : Is "IntToFloat",f(0)=-98765432109,1 : Is "FloatToInt",r(8),1235 : Is "Sine",f(1)=Sin(0.5),1
Is "Map",r(9),&H808080 : Is "FloatToStr",r(10),Asc("2")*65536+Asc(".")*256+Asc("5") : Is "slotrec",r(11),marker%
Is "rectangle",Pixel(429,19)=(RGB(red) And &HFFFFFF) And Pixel(430,19)=0,1 : Is "line",Pixel(460,40),RGB(white) : Is "circle",Pixel(500,100)=(RGB(green) And &HFFFFFF) And Pixel(512,100)=0,1 : Is "triangle",Pixel(555,30),RGB(cyan)
Is "pixel",Pixel(405,5),RGB(magenta) : Is "read and draw",Pixel(603,13),RGB(red) : Is "MoveBuffer",Pixel(639,69),RGB(red) : Is "mycopysafe",r(12),1
Is "timer",r(13)>=2000 And r(13)<30000,1 : Is "fasttimer",r(14)>1000,1 : Is "ticks",r(15)>0,1 : Is "GetMemory",r(16),0 : Is "CFuncRam",r(17),1
Print "done"
End
"""
T4 = "INTEGER, STRING, STRING, STRING"
def groups():
    for k in ("m7", "m0"):
        what = "CMM2" if k == "m7" else "PicoMite"
        yield "tables " + k, TABLE + csub(k, "table", T4), NTABLE
        yield "drawing " + k, DRAWS + csub(k, "draws", "INTEGER"), NDRAWS
        yield "memory " + k, OTHER + csub(k, "sixteen", ",".join(["INTEGER"] * 16)) + csub(k, "probe", "INTEGER"), 7
        yield "registers " + k, CHIP + csub(k, "chip", "INTEGER"), 8
        yield "interrupts " + k, EVERY + csub(k, "every", "INTEGER, INTEGER"), 5
        yield "BASIC from it " + k, CALLS + csub(k, "callback", "INTEGER, STRING"), 4
        yield "threads " + k, THREADS + csub(k, "turns", "INTEGER, INTEGER"), 3
        yield "a drawing function " + k, TAKE + csub(k, "take", "INTEGER, INTEGER"), 2
    yield "the older table", OLD + csub("m7", "old", "INTEGER, STRING, FLOAT"), OLD.count("Is \"")
WRONG = {1: r"CSUB wrong at &H[0-9A-F]+: .*instruction DE01", 2: r"CSUB wrong at .*reads address &H12345678", 3: r"writes to address &H70000004", 4: r"CSUB wrong at .*stack is full", 5: r"instruction|no code|address",
    6: "said by the CSUB", 7: r"writes to address &H[0-9A-F]+", 8: "no code", 9: "no code|instruction", 10: r"instruction EEB20A40"}
def flash(b): return hashlib.sha256(open(os.path.join(b.home, ".mmbasic.flash"), "rb").read()).hexdigest()
def wants(n): return not a or any(x in n for x in a)
def prompt(b, what): r = b.cmd("Print 6*7"); check(what + ": the prompt", "42" in r, repr(r[-200:]))

b = Board()
for name, text, n in groups():
    if wants(name): judge(name, b.run("t.bas", text), n)
was = flash(b)
if wants("memory"):                                         # (the options and the library are kept there: a CSUB changes none of it)
    for k in ("m7", "m0"): b.run("t.bas", OTHER + csub(k, "sixteen", ",".join(["INTEGER"] * 16)) + csub(k, "probe", "INTEGER"))
    check("flash.bin as it was", flash(b) == was)
for k in ("m7", "m0"):
    if wants("errors"):
        for kind, pat in WRONG.items():
            if kind == 10 and k == "m0": continue
            text = "Dim integer k=%d\nPrint \"before\"\nwrong k\nPrint \"after\"\nEnd\n" % kind + csub(k, "wrong", "INTEGER"); r = b.run("t.bas", text)
            check("error %d %s" % (kind, k), re.search(r"Error in line 3: .*(%s)" % pat, r, re.I) and "after" not in r, repr(r[-300:]))
            r = b.run("t.bas", "Dim integer k=%d, i\nFor i=1 To 20\n  On Error Skip\n  wrong k\n  If MM.Errno=0 Then Print \"none\"\nNext\nPrint \"after\";i\nEnd\n" % kind + csub(k, "wrong", "INTEGER"))
            check("error %d %s, passed over 20 times" % (kind, k), "after 21" in r and "none" not in r, repr(r[-300:]))
        prompt(b, "after the errors")
    if wants("handlers"):                                   # what goes wrong in an interrupt is an error of the program, and the handler is off
        for kind, pat in {3: "writes to address &H70000000", 4: "does not return", 5: "from the handler", 6: "not for an interrupt"}.items():
            text = "Dim integer k=%d, n, i\nevery k,n\nTimer=0\nDo\n  i=i+1\nLoop Until Timer>4000\nPrint \"after\"\nEnd\nSub tick\nEnd Sub\n" % kind + csub(k, "every", "INTEGER, INTEGER"); t0 = time.time(); r = b.run("t.bas", text)
            check("handler %d %s" % (kind, k), re.search(r"Error in line [456]: .*(%s)" % pat, r, re.I) and "after" not in r, repr(r[-300:]))
        prompt(b, "after the handlers' errors")
    if wants("Ctrl-C"):
        b.put("t.bas", "Dim integer n\nPrint \"go\"\nforever n\nPrint \"after\"\nEnd\n" + csub(k, "forever", "INTEGER")); b.c.s.sendall(b'RUN "t.bas"\r'); b.c.read(5, b"go\r\n"); time.sleep(.5); b.c.s.sendall(b"\x03"); t0 = time.time(); r = b.text(b.c.read(5))
        check("Ctrl-C " + k, "> " in r and "after" not in r and time.time() - t0 < 1, repr(r[-200:]))
        r = b.cmd("Print n"); m = re.search(r"\n\s*(\d+)\n", r); check("it ran " + k, m and int(m.group(1)) > 1000000, r)
        prompt(b, "after Ctrl-C")
        b.put("t.bas", "Dim integer n,k=1\nPrint \"go\"\nquiet k,n\nPrint \"after\"\nEnd\n" + csub(k, "quiet", "INTEGER, INTEGER")); b.c.s.sendall(b'RUN "t.bas"\r'); b.c.read(5, b"go\r\n"); time.sleep(.5); b.c.s.sendall(b"\x03"); r = b.text(b.c.read(5))
        check("Ctrl-C with the interrupts off " + k, "> " in r and "after" not in r, repr(r[-200:])); prompt(b, "after that")
        r = b.run("t.bas", "Dim integer n,k=0\nquiet k,n\nTimer=0\nPause 100\nPrint \"later\";Timer\nk=2\nquiet k,n\nEnd\n" + csub(k, "quiet", "INTEGER, INTEGER"))
        check("interrupts left off " + k, re.search(r"later 1\d\d", r) and re.search(r"Error in line 7: .*DE02", r), repr(r[-300:])); prompt(b, "and after that")
if wants("include"):
    b.put("part.inc", csub("m7", "table", T4)); judge("in an included file", b.run("t.bas", TABLE + "#Include \"part.inc\"\n"), NTABLE)
if wants("library"):
    b.run("lib.bas", csub("m7", "table", T4) + csub("m7", "forever", "INTEGER") + csub("m7", "every", "INTEGER, INTEGER")); r = b.cmd("Library Save")
    judge("in the library", b.run("t.bas", TABLE), NTABLE); judge("interrupts from the library", b.run("t.bas", EVERY), 5)
    b.end(); b.start(); judge("in the library after a new start", b.run("t.bas", TABLE), NTABLE)
    was = flash(b); b.run("t.bas", TABLE); check("flash.bin as it was, with a library", flash(b) == was)
    r = b.cmd("Library Delete"); r = b.run("t.bas", TABLE); check("the library deleted", "Error" in r, r[-200:])
if wants("changes"):                                        # another program's CSUB, and the same name with other code, are not the first one's
    for i in range(6):
        k = ("m7", "m0")[i & 1]; judge("again %d" % i, b.run("t%d.bas" % (i % 3), "' " + "x" * i * 7 + "\n" + TABLE + csub(k, "table", T4)), NTABLE)
if wants("speed"):
    for k in ("m7", "m0"):
        r = b.run("t.bas", "Dim integer n=20000000, o\nDim float x=1, t\nTimer=0\nwork n,o,x\nt=Timer\nPrint \"ms\";t;o\nEnd\n" + csub(k, "work", "INTEGER, INTEGER, FLOAT"), 60); m = re.search(r"ms ([\d.]+)", r); check("speed " + k, bool(m), r)
        if m: print("%s: 20 million rounds of whole numbers%s in %s ms" % (k, " and 2 million of floats" if k == "m7" else "", m.group(1)))
if wants("PICOMITE"):
    r = b.run("t.bas", "Option Picomite HDMI\n" + TABLE + csub("m0", "table", T4)); judge("under OPTION PICOMITE", r, NTABLE)
    r = b.cmd("Print MM.Info(CALLTABLE)"); check("MM.INFO(CALLTABLE)", re.search(r"\d{6,}", r), r); b.cmd("Option Picomite None")
b.end()
if wants("large"):
    b = Board("-large", "600")
    for name, text, n in groups():
        if name.split()[0] in ("tables", "BASIC", "threads", "the"): judge("large: " + name, b.run("t.bas", text), n)
    r = b.run("t.bas", "Dim integer x(40000000), n(15), i\nx(40000000)=5\nsixteen x(40000000),x(40000000),x(1),x(1),x(1),x(1),x(1),x(1),x(1),x(1),x(1),x(1),x(1),x(1),x(1),x(1)\nPrint \"sum\";x(40000000)\nEnd\n" + csub("m7", "sixteen", ",".join(["INTEGER"] * 16)))
    check("large: an array of 320 MB", "sum 15" in r, r[-200:]); b.end()
shutil.rmtree(TMP, ignore_errors=True); print("%d right, %d wrong" % (right, bad)); sys.exit(bad != 0)
