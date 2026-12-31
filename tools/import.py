#!/usr/bin/env python3
"""Copies the CMM2's source into core/ and makes the changes Windows needs (tools/patches.py). The CMM2's own files are
never written. Run it again after the CMM2 has changed: a change that no longer fits stops it with the file's name.

    python tools/import.py [CMM2 folder]          default: ../CMM2V1.5
"""
import os, re, shutil, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
CMM2 = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(os.path.dirname(ROOT), "CMM2V1.5")
sys.path.insert(0, HERE); sys.dont_write_bytecode = True
import patches

def read(p): return open(p, encoding="latin-1", newline="").read().replace("\r\n", "\n")

def func_span(s, name, where):
    """The definition of function `name`: from the start of its line (attributes included) to its closing brace."""
    for m in re.finditer(r"^[A-Za-z_][^\n;{}]*?\b%s\s*\(" % re.escape(name), s, re.M):
        i = s.index("(", m.end() - 1); d = 0; n = len(s)
        while True:                                     # the parameter list
            if s[i] == "(": d += 1
            elif s[i] == ")":
                d -= 1
                if d == 0: break
            i += 1
        j = i + 1
        while True:                                     # what follows: a body, or a ; (a prototype)
            t = re.match(r"\s+|//[^\n]*\n|/\*.*?\*/|__attribute__\s*\(\(.*?\)\)", s[j:], re.S)
            if not t: break
            j += t.end()
        if j >= n or s[j] != "{": continue
        return m.start(), body_end(s, j)
    raise SystemExit("%s: no function %s" % (where, name))

def body_end(s, j):
    d = 0; n = len(s)
    while j < n:
        c = s[j]
        if c == "/" and s[j + 1] == "/": j = s.index("\n", j); continue
        if c == "/" and s[j + 1] == "*": j = s.index("*/", j) + 2; continue
        if c in "\"'":
            q = c; j += 1
            while s[j] != q: j += 2 if s[j] == "\\" else 1
        elif c == "{": d += 1
        elif c == "}":
            d -= 1
            if d == 0: return j + 1
        j += 1
    raise SystemExit("unbalanced braces")

def apply(rel, s):
    for p in patches.PATCHES.get(rel, []):
        kind = p[0]
        if kind == "cut":                               # functions taken out: the Windows layer has its own
            for f in p[1:]:
                a, b = func_span(s, f, rel)
                s = s[:a] + "/* %s: the Windows layer's */" % f + "\n" * s.count("\n", a, b) + s[b:]
        elif kind == "sub":                             # ("sub", old, new[, count]): exact text
            want = p[3] if len(p) > 3 else 1
            n = s.count(p[1])
            if n != want: raise SystemExit("%s: %d of %r, expected %d" % (rel, n, p[1][:70], want))
            s = s.replace(p[1], p[2])
        elif kind == "re":                              # ("re", pattern, new[, count: 0 any])
            want = p[3] if len(p) > 3 else 1
            s, n = re.subn(p[1], p[2], s, flags=re.M)
            if n != want and (want or not n): raise SystemExit("%s: %d of /%s/, expected %d" % (rel, n, p[1][:70], want))
        elif kind == "end": s += p[1]
        else: raise SystemExit("patch kind " + kind)
    return s

out = os.path.join(ROOT, "core"); files = []
for src, dst in patches.TREES:
    base = os.path.join(CMM2, src)
    for d, ds, fs in os.walk(base):
        ds[:] = [x for x in ds if not patches.skip_dir(os.path.relpath(os.path.join(d, x), CMM2).replace("\\", "/"))]
        for f in fs:
            rel = os.path.relpath(os.path.join(d, f), CMM2).replace("\\", "/")
            if patches.wanted(rel): files.append((rel, rel))
seen = set(); wrote = 0
for rel, to in files:
    p = os.path.join(CMM2, rel); q = os.path.join(out, to); seen.add(os.path.normcase(q))
    s = read(p); s = patches.tree(rel, apply(rel, s))
    if rel in patches.PATCHES: patches.USED.add(rel)
    if os.path.exists(q) and open(q, encoding="latin-1", newline="").read() == s: continue
    os.makedirs(os.path.dirname(q), exist_ok=True)
    open(q, "w", encoding="latin-1", newline="").write(s); wrote += 1
left = set(patches.PATCHES) - patches.USED
if left: raise SystemExit("patches for files that were not copied: " + ", ".join(sorted(left)))
gone = 0
for d, _, fs in os.walk(out):                           # files this script wrote before that are no longer wanted
    for f in fs:
        q = os.path.join(d, f)
        if os.path.normcase(q) not in seen: os.remove(q); gone += 1
print("%d files in core, %d written, %d removed" % (len(files), wrote, gone))
os.makedirs(os.path.join(ROOT, "Inc"), exist_ok=True)      # what the apps are built with (tools/sdk), where the CMM2's repository has it
import glob
for f in ["core/Inc/cmm2img.h", "core/Inc/cmm2user.h", "win/cmm2win.h"] + ["core/Inc/" + os.path.basename(x) for x in glob.glob(os.path.join(ROOT, "core/Inc/*mod.h"))]:
    s = open(os.path.join(ROOT, f), "rb").read(); q = os.path.join(ROOT, "Inc", os.path.basename(f))
    if not f.endswith("hxcmod.h") and (not os.path.exists(q) or open(q, "rb").read() != s): open(q, "wb").write(s)
