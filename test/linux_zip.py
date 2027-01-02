#!/usr/bin/env python3
"""linux_zip.py [-small] PROGRAMS.zip OUT.zip [apps-linux/MACHINE]: Windows' programs zip with the Linux builds of its apps in it, for the tests (not made smaller, without -small)."""
import glob, os, platform, re, sys, zipfile
SMALL = "-small" in sys.argv; SMALL and sys.argv.remove("-small"); HOW = zipfile.ZIP_DEFLATED if SMALL else zipfile.ZIP_STORED
A = sys.argv[3] if len(sys.argv) > 3 else os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + "/apps-linux/" + (os.environ.get("MMB_ARCH") or platform.machine()); PUT = {"doom": "Doom/", "scummvm": "quest/", "micropython": ""}
mine = {PUT.get(d, d + "/") + os.path.basename(f): f for f in glob.glob(A + "/*/*") if f.endswith((".app", ".mod")) for d in [os.path.basename(os.path.dirname(f))]}; src = zipfile.ZipFile(sys.argv[1]); no = []
VERSION = "8.00.00RC3"
START = """Getting started with the programs of MMBasic for Linux
======================================================

They are already in place: this folder, MMBasic in your Documents, is MMBasic's
drive A:

1. In MMBasic type:

     RUN "roms.bas"

   This fetches the files that some of the emulators need and that cannot
   come with them.

2. Start a program from its folder:

     CHDIR "A:/nes"
     RUN "nes.app"

README.txt has a few lines on every program, and the App User Guide
(Colour_Maximite_2_App_User_Guide.pdf, with the CMM2's firmware) has a
chapter on each.

"""
def texts(name, s):                             # what the two texts at the top say of Windows and of unpacking
    t = s.decode("utf-8").replace("\r\n", "\n")
    if name == "GETTING_STARTED.txt": t = START + t[t.index("The Amiga still needs"):]
    else:
        for a, b in (("Programs for MMBasic for Windows, version", "Programs for MMBasic for Linux, version"), ("===\n\nThese are the Colour Maximite 2's programs, built for Windows from the same\nsource,", "===\n\nThese are the Colour Maximite 2's programs, built for Linux from the same\nsource,"),
                     ("Unzip everything here into the folder MMBasic in your Documents, keeping the\nfolders. That is MMBasic's drive A:\n", "They are in the folder MMBasic in your Documents, which is MMBasic's drive A:\n"), ("five steps from this zip to a running program", "how to start your first program")):
            assert t.count(a) == 1, a; t = t.replace(a, b)
        t = re.sub(r"(?<=^Programs for MMBasic for Linux, version )\S+", VERSION, t)
        for a, b in (("The Windows builds here", "The Linux builds here"), ("MMBasic.exe has its own", "MMBasic has its own"), ("MMBasic for Windows: https://github.com/UKTailwind/MMBasic-for-Windows", "MMBasic for Linux: https://github.com/UKTailwind/MMBasic-for-Windows"), ("this zip: copy your own hexen.wad", "here: copy your own hexen.wad")):
            assert t.count(a) == 1, a; t = t.replace(a, b)
        a = " They have parts of MinGW-w64's C\nlibrary in them (licences/MinGW.txt).\n"; assert t.count(a) == 1; t = t.replace(a, "\n")
    return t.encode("utf-8")
with zipfile.ZipFile(sys.argv[2], "w", HOW, compresslevel=9 if SMALL else None) as z:
    for i in src.infolist():
        if i.filename == "licences/MinGW.txt": continue        # (Windows' C library: the Linux apps use the computer's own)
        if i.filename in mine: z.write(mine.pop(i.filename), i.filename)
        elif i.filename.endswith((".app", ".mod")): no.append(i.filename)
        else: z.writestr(i, texts(i.filename, src.read(i)) if i.filename in ("README.txt", "GETTING_STARTED.txt") else src.read(i), HOW)
print("not in the zip:", " ".join(sorted(mine))); print("no Linux build:", " ".join(no))
