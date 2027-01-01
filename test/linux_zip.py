#!/usr/bin/env python3
"""linux_zip.py [-small] PROGRAMS.zip OUT.zip [apps-linux/MACHINE]: Windows' programs zip with the Linux builds of its apps in it, for the tests (not made smaller, without -small)."""
import glob, os, platform, sys, zipfile
SMALL = "-small" in sys.argv; SMALL and sys.argv.remove("-small"); HOW = zipfile.ZIP_DEFLATED if SMALL else zipfile.ZIP_STORED
A = sys.argv[3] if len(sys.argv) > 3 else os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + "/apps-linux/" + platform.machine(); PUT = {"doom": "Doom/", "scummvm": "quest/", "micropython": ""}
mine = {PUT.get(d, d + "/") + os.path.basename(f): f for f in glob.glob(A + "/*/*") if f.endswith((".app", ".mod")) for d in [os.path.basename(os.path.dirname(f))]}; src = zipfile.ZipFile(sys.argv[1]); no = []
with zipfile.ZipFile(sys.argv[2], "w", HOW, compresslevel=9 if SMALL else None) as z:
    for i in src.infolist():
        if i.filename in mine: z.write(mine.pop(i.filename), i.filename)
        elif i.filename.endswith((".app", ".mod")): no.append(i.filename)
        else: z.writestr(i, src.read(i), HOW)
print("not in the zip:", " ".join(sorted(mine))); print("no Linux build:", " ".join(no))
