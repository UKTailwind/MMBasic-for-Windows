#!/usr/bin/env python3
"""Lists the places in core/ where a signed 32-bit integer is made into a pointer: with its top bit set it would become a
wrong 64-bit address (an unsigned one is right). In WSL: casts.py. The compiler's warnings give the casts, and its RTL
which of them extend a sign."""
import os, re, subprocess, sys, tempfile, glob, concurrent.futures as cf
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); sys.path.insert(0, "."); sys.argv = sys.argv[:1]
import build
def one(j):
    f, cmd = j[0], j[1]
    if not f.endswith(".c") or f.startswith("win/os"): return []
    with tempfile.TemporaryDirectory() as d:
        r = subprocess.run([x for x in cmd if x not in ("-O2", "-w")] + ["-O0", "-Wint-to-pointer-cast", "-fdump-rtl-expand=" + d + "/rtl", "-c", f, "-o", d + "/x.o"], capture_output=True, text=True, errors="replace")
        cast = set(re.findall(r"^(\S+?:\d+:\d+): warning: cast to pointer from integer of different size", r.stderr, re.M))
        try: t = open(d + "/rtl", encoding="latin-1").read()
        except OSError: return [("?:0:0", f + " " + r.stderr[-200:])]
        # the insns that extend a sign to 64 bits, by line; the cast's own operand may be at another column
        sx = set(a + ":" + b for a, b in re.findall(r'\(sign_extend:DI \((?:reg|mem|subreg)[^\n]*?"([^"\n]+\.[ch])":(\d+):', t))
        return [(c, "") for c in cast if c.rsplit(":", 1)[0] in sx]
with cf.ThreadPoolExecutor(os.cpu_count()) as x:
    seen = set()
    for r in x.map(one, list(build.jobs())):
        for at, e in sorted(r, key=lambda q: int(q[0].split(":")[-2])):
            if at in seen: continue
            seen.add(at); f, n, c = at.rsplit(":", 2)
            print(at, e or open(f, encoding="latin-1").read().split("\n")[int(n) - 1].strip()[:150])
