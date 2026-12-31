#!/usr/bin/env python3
"""limits.py: a program has a CMM2 G3's limits, and with OPTION MEMORY LARGE the PC's. Each of these programs needs more than a CMM2 has: refused by the first, right by the second."""
import os, re, shutil, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME, WSL, wsl, drive
HOME = tempfile.mkdtemp(prefix="mmb4w-limits"); bad = 0
def prog(name, text):
    with open(os.path.join(HOME, name), "w", newline="\r\n") as f: f.write(text)
N = 3000
P = {
 "variables": ("Option Explicit\n" + "".join("Dim integer v%d=%d\n" % (i, i) for i in range(N)) + "Dim integer s\n" + "".join("s=s+v%d\n" % i for i in range(N)) + "Print \"R \";s\n", N * (N - 1) // 2),
 "subs": ("Dim integer s\n" + "".join("add%d\n" % i for i in range(2000)) + "Print \"R \";s\nEnd\n" + "".join("Sub add%d\n  s=s+%d\nEnd Sub\n" % (i, i) for i in range(2000)), 1999000),
 "locals": ("Dim integer t\nt=big(1)\nPrint \"R \";t\nEnd\nFunction big(a) As integer\n" + "".join("Local integer z%d=%d\n" % (i, i) for i in range(1500)) + "big=z0" + "".join("\nbig=big+z%d" % i for i in range(1, 1500)) + "\nEnd Function\n", 1499 * 750),
 "recursion": ("Dim integer t\nt=sum(900)\nPrint \"R \";t\nEnd\nFunction sum(n As integer) As integer\n  Local integer k=n\n  If n=0 Then\n    sum=0\n  Else\n    sum=n+sum(n-1)\n  EndIf\n  If k<>n Then Error \"local\"\nEnd Function\n", 405450),
 "nested sub": ("Dim integer c\ndeep 950\nPrint \"R \";c\nEnd\nSub deep n As integer\n  Local integer k=n\n  c=c+1\n  If n>1 Then deep n-1\n  If k<>n Then Error \"local\"\nEnd Sub\n", 950),
 "arrays": ("Dim float a(10000000)\nDim integer b(4000,4000), i\nFor i=0 To 10000000 Step 1000000\n  a(i)=i\nNext\nb(4000,4000)=7 : b(0,0)=1\nPrint \"R \";Int(Math(Sum a()))+b(4000,4000)+b(0,0)+b(4000,3999)\n", 55000008),
 "files": ("Dim integer i, t\nDim string l\nFor i=1 To 60\n  Open \"f\"+Str$(i)+\".txt\" For Output As #i\nNext\nFor i=1 To 60\n  Print #i, i*i\nNext\nFor i=1 To 60\n  Close #i\nNext\nFor i=1 To 60\n  Open \"f\"+Str$(i)+\".txt\" For Input As #1\n  Line Input #1, l\n  t=t+Val(l)\n  Close #1\n  Kill \"f\"+Str$(i)+\".txt\"\nNext\nPrint \"R \";t\n", 73810),
 "long program": ("Dim integer s\n" + "".join("s=s+%d ' line number %d of a program much longer than a Colour Maximite 2 can hold, so here is some more text\nPrint @(0,0) \"the text of line %d, a string in the program\";\n" % (i % 7, i, i) for i in range(20000)) + "Print \"R \";s\n", sum(i % 7 for i in range(20000))),
 "structures": ("".join("Type t%d\n  a%d As integer\n  b As float\nEnd Type\n" % (i, i) for i in range(100)) + "Dim q As t99\nq.a99=5 : q.b=2.5\nPrint \"R \";q.a99*2+q.b*2\n", 15),
}
def run(args, large):
    global bad
    c = Con(port=2496, exe=os.path.join(HERE, "..", EXENAME), home=HOME, args=["-mute", "-local"] + args); c.read(3)
    for n, (t, want) in P.items():
        f = n.replace(" ", "") + ".bas"; prog(f, t); t0 = time.time(); c.s.sendall(('RUN "%s"\r' % f).encode()); r = c.read(60)[-400:]; dt = time.time() - t0
        r = re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", r); m = re.search(r"R +(-?\d+)", r); e = re.search(r"(Error[^\r\n]*|[^\r\n]*(?:emory|many)[^\r\n]*)", r)
        ok = (m and int(m.group(1)) == want) if large else (not m and e is not None)
        bad += not ok; print("%s %-13s %s  %.2f s" % ("ok  " if ok else "FAIL", n, m.group(1) if m else e.group(1) if e else repr(r[-200:]), dt))
    c.s.sendall(b"PRINT 6*7\r"); r = c.read(5); print("ok   and the prompt is there" if "42" in r else "FAIL no prompt: %r" % r[-100:]); bad += "42" not in r; c.p.kill(); c.p.wait()
print("a CMM2 G3's:"); run([], 0)
print("large:"); run(["-large"], 1)
shutil.rmtree(HOME, ignore_errors=True); print("%d wrong" % bad); sys.exit(bad != 0)
