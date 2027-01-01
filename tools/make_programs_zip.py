#!/usr/bin/env python3
"""make_programs_zip.py CMM2_PROGRAMS.zip [OUT.zip]: MMBasic_for_Windows_Programs.zip, to be unpacked into Documents\\MMBasic.

CMM2_PROGRAMS.zip is the programs zip of a CMM2 release, AS PUBLISHED (never a folder of one's own: there may be games in it). All of it is carried over
as it is, but:
  - each .app and .mod is this version's, from apps/. One that has no Windows build stops it, unless its folder is in OUT;
  - the files of ADD: what the Windows version needs besides, and Plumb;
  - README.txt and GETTING_STARTED.txt are made for Windows from the CMM2's. An edit that no longer finds its text stops it.
Every folder in the README's list must be in the zip, and every folder in the zip in the list."""
import glob, hashlib, os, re, sys, time, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); sys.dont_write_bytecode = True; import patches
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); CMM2 = os.environ.get("CMM2") or os.path.join(os.path.dirname(ROOT), "CMM2V1.5"); PUT = {"doom": "Doom/", "scummvm": "quest/", "micropython": ""}      # (its folders with other names)
OUT = ("zeptoforth/", "licences/zeptoforth-", "licences/firmware-BTstack", "licences/firmware-cyw43", "licences/firmware-lwIP")      # what is not in it: a Forth in ARM code, and the licences of the CMM2's radio
TESTS = ("bcrun.app", "play.app", "tlstest.app", "pdcdemo.app")                                                                     # built with the apps, for tests only
ADD = {"plumb/pak0.pak": CMM2 + "/apps/plumb/out/pak0.pak", "licences/MinGW.txt": ROOT + "/data/licences/MinGW.txt"}
VERSION = re.search(r'#define VERSION\s+"([^"]+)"', open(ROOT + "/core/Inc/version.h", encoding="latin-1").read()).group(1)
SOURCE = "github.com/UKTailwind/MMBasic-for-Windows"

HEAD = """Programs for MMBasic for Windows, version %s
%s

These are the Colour Maximite 2's programs, built for Windows from the same
source, with the files they need. They are written in C and C++ and run with
MMBasic's RUN command. Colour_Maximite_2_App_User_Guide.pdf tells you how to
start, use and leave each of them:
https://github.com/UKTailwind/CMM2V1.5/releases/latest

Unzip everything here into the folder MMBasic in your Documents, keeping the
folders. That is MMBasic's drive A:

%s
From here on the text is the CMM2's own. On a PC:

- "the SD card" is the folder MMBasic in your Documents;
- everything here runs, whichever Generation of the CMM2 it is said to need;
- the PC's network is used, and OPTION WIFI is not needed;
- gamepads and other USB devices go into any socket, or a hub;
- the changes listed for the CMM2's versions are in these programs too, and no
  firmware is needed.


"""
CC = """The C compiler
--------------
  RUN "hello.c"

  CC "game.bas"
  RUN "game.b.bc"

The cc folder has to be at A:/cc. RUN of a .c file compiles it if it needs it,
and runs it. CC compiles a program written in C, and also an MMBasic program,
which it translates to C first. The .bas file is not changed, and RUN
"game.bas" still runs it with the interpreter. Read what CC reports: a line it
cannot translate is left out. mmbrun.app, in the same folder, runs what the
compiler makes. Its manual is Colour_Maximite_2_C_Compiler.pdf, with the CMM2's
firmware.

On a PC the compiler makes bytecode, and on a CMM2 ARM code: copy the .c or
.bas file from one to the other, not the .bc.


"""
PLUMB = """Plumb
-----
  CHDIR "A:/plumb"
  RUN "plumb.app"

An original puzzle game in three dimensions, drawn by Quake's renderer, in
which every wall is a floor. Go right up to a brass panel, face it and press
Space: the whole room turns until that wall is under your feet, and everything
loose in it falls. There are eighteen rooms, and each has a way out.

  Keys and mouse                             Gamepad
  W A S D, arrows up and down                left stick, d-pad    walk
  mouse, arrows left and right               right stick, d-pad   turn and look
  Space, Enter, left button                  A                    turn the room
  U, Backspace, right button                 B                    take a turn back
  R                                          Select               the room again
  Esc                                        Start                the menu

Ctrl-C leaves it. How far you have got is kept in plumb.sav, in its folder.


"""
BUILT = """The Windows builds here are made from the source named for each, with the
changes in tools/app_patches.py, by tools/apps.py and tools/sdk of
%s. "The firmware's repository"
is https://github.com/UKTailwind/CMM2V1.5. They have parts of MinGW-w64's C
library in them (licences/MinGW.txt).

""" % SOURCE
PLUMB_L = """plumb.app and     Copyright 2026-2027 Peter Mather, on id Software's Quake engine: GNU
pak0.pak          GPL version 2 (licences/GPL-2.0.txt). The rooms, pictures and
                  sounds are its own, and nothing of Quake's data is in it. Its
                  source is apps/plumb of the firmware's repository.
"""
END = """MMBasic.exe has its own licence and its libraries', which it shows with
LIST "A:/licences.txt".

MMBasic for Windows: https://%s
Using all of these programs: Colour_Maximite_2_App_User_Guide.pdf
Writing programs of your own: Colour_Maximite_2_Loadable_Programs.pdf
Using the 386 PC: Colour_Maximite_2_386_PC_Emulator.pdf
Compiling C and MMBasic: Colour_Maximite_2_C_Compiler.pdf
The four are with the CMM2's firmware: https://github.com/UKTailwind/CMM2V1.5/releases/latest
""" % SOURCE
START = """Getting started with the programs for MMBasic for Windows
=========================================================

1. Start MMBasic.exe once. It makes the folder MMBasic in your Documents, which
   is its drive A:

2. Unzip this file into that folder, so that it has the folders Doom, nes and so
   on.

3. In MMBasic type:

     RUN "roms.bas"

   This fetches the files that some of the emulators need and that cannot
   come in the zip.

That is all. Now start a program from its folder:

     CHDIR "A:/nes"
     RUN "nes.app"

"""

def readme(s):
    def cut(s, a, b, new=""):                    # from a up to b
        if s.count(a) != 1: sys.exit("README.txt: %d of %r" % (s.count(a), a[:60]))
        i = s.index(a); j = s.index(b, i + 1); return s[:i] + new + s[j:]
    def sub(s, a, b, n=1):
        if s.count(a) != n: sys.exit("README.txt: %d of %r" % (s.count(a), a[:60]))
        return s.replace(a, b)
    i = s.index("  A:/GETTING_STARTED.txt"); j = s.index("\n\nThey need firmware ", i); k = s.index("MicroPython (Generation", j); L = s[i:j] + "\n"; s = s[k:]
    L = cut(L, "  A:/zeptoforth/", "  A:/wordgrinder/"); L = sub(L, "  A:/quake/ ", "  A:/plumb/                   Plumb, a puzzle game in rooms where any wall can be\n                              the floor\n  A:/quake/ ")
    L = sub(L, ", with spelling on a\n                              Generation 2", ", with spelling")
    L = sub(L, "folder of the SD card in step with a repository\n                              on GitHub", "folder in step with a repository on GitHub")
    L = re.sub(r"\s+\((?:Generation 2|Generation 2 or 3|with the\s+WiFi|Generation 2 or 3, with the WiFi)\)", "", L); L = sub(L, "(Generation 2 or 3), with the", "with the", 0) if "(Generation 2 or 3), with the" not in L else L.replace(" (Generation 2 or 3), with", ", with")
    s = re.sub(r"^(\S.*?) \(Generation [^)]*\)\n-+\n", lambda m: "%s\n%s\n" % (m.group(1), "-" * len(m.group(1))), s, flags=re.M)
    s = cut(s, "The C compiler\n---", "NES emulator\n---", CC); s = cut(s, "zeptoforth\n---", "Quake\n---", PLUMB)
    s = sub(s, "audio and image modules, SQLite, ulab and the machine module on the rear\nI/O pins (by the PicoMite's GP numbers: GP40 to GP46 and ADC(n) as on a\nPC3, Pin(\"LED\") the SD card's light). The SD card is at / and the USB\ndrive at /usb. ",
        "audio and image modules, SQLite, ulab and the machine module, whose pins do\nnothing on a PC. The folder MMBasic is at /. @micropython.native is taken as\nplain Python here, and viper and asm_thumb, which are for ARM code, are refused.\n")
    s = sub(s, 'RUN "vt100.app", COM4 115200', 'RUN "vt100.app", COM6 115200'); s = sub(s, "computer, on COM1, COM2 or a USB serial device (COM4 to COM7), with libvterm and", "computer, on any of the PC's COM ports (LIST COM PORTS shows them), with libvterm and")
    s = sub(s, "\nLicences and source code\n------------------------\n", "\nLicences and source code\n------------------------\n" + BUILT); s = cut(s, "zeptoforth        zeptoforth: MIT", "vt100.app         libvterm", PLUMB_L)
    s = sub(s, "cc.app            The compiler (cc0, cc1, cc2)", "cc.app and        The compiler (cc0, cc1, cc2)"); s = sub(s, "\n                  (licences/GPL-3.0.txt). The translator from MMBasic to C:", "\nmmbrun.app        (licences/GPL-3.0.txt). The translator from MMBasic to C:")
    s = s[:s.index("The firmware (CMM2_MMBasic_")] + END
    t = "Programs for MMBasic for Windows, version " + VERSION; return patches.years(HEAD % (VERSION, "=" * len(t), L) + s)      # (the last year of ours: tools/patches.py)

def main():
    gone = [f for f in ADD.values() if not os.path.exists(f)]
    if gone: sys.exit("not there: " + ", ".join(gone))
    src = zipfile.ZipFile(sys.argv[1]); out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "MMBasic_for_Windows_Programs.zip"); mine = {}; used = set()
    for f in sorted(glob.glob(ROOT + "/apps/*/*.app") + glob.glob(ROOT + "/apps/*/*.mod")):
        d = os.path.basename(os.path.dirname(f)); n = os.path.basename(f)
        if open(f, "rb").read(2) != b"MZ": sys.exit("not a Windows build: " + f)
        if n not in TESTS: mine[PUT.get(d, d + "/") + n] = f
    text = lambda n: src.read(n).decode("utf-8").replace("\r\n", "\n")
    r = readme(text("README.txt")); g = text("GETTING_STARTED.txt"); a = g.index("README.txt has a few lines"); new = {"README.txt": r, "GETTING_STARTED.txt": START + g[a:].replace("posted with the firmware", "with the CMM2's firmware")}
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        def put(n, data, when):
            i = zipfile.ZipInfo(n, when); i.compress_type, i.external_attr = zipfile.ZIP_DEFLATED, 0o644 << 16; z.writestr(i, data, compresslevel=9)
        when = lambda f: time.localtime(os.path.getmtime(f))[:6]
        for i in src.infolist():
            if i.filename.startswith(OUT): continue
            if i.is_dir(): z.writestr(i, b""); continue         # (an emulator's empty folder)
            if i.filename in new: put(i.filename, new[i.filename].replace("\n", "\r\n").encode("utf-8"), time.localtime()[:6])
            elif i.filename in mine: put(i.filename, open(mine[i.filename], "rb").read(), when(mine[i.filename])); used.add(i.filename)
            else:
                b = src.read(i)
                if b[:7] == b"CMM2IMG" or i.filename.endswith((".app", ".mod")): sys.exit("no Windows build of " + i.filename)
                put(i.filename, b, i.date_time)
        for n in mine:
            if n not in used: put(n, open(mine[n], "rb").read(), when(mine[n]))
        for n, f in ADD.items(): put(n, open(f, "rb").read(), when(f))
    z = zipfile.ZipFile(out); names = z.namelist(); have = {n.split("/")[0].lower() for n in names if "/" in n}; said = {f.lower() for f in re.findall(r"^  A:/([^/ ]+)/ ", r, re.M)}
    bad = ["there twice: " + n for n in {n.lower() for n in names} if sum(x.lower() == n for x in names) > 1] + ["in the README, not in the zip: " + f for f in said - have] + ["in the zip, not in the README's list: " + f for f in have - said]
    bad += ["the README names it: " + f for f in set(re.findall(r"licences/([A-Za-z0-9._+-]+\.(?:txt|md))", r)) if "licences/" + f not in names]
    if z.testzip() or bad: z.close(); os.remove(out); sys.exit("NOT MADE: " + "\n  ".join(bad or ["damaged"]))
    print("besides the CMM2's:", ", ".join(sorted(set(names) - set(src.namelist())))); print("left out:", ", ".join(sorted(set(src.namelist()) - set(names))))
    print("%s: %d files, %.1f MB, sha256 %s" % (out, len(names), os.path.getsize(out) / 1e6, hashlib.sha256(open(out, "rb").read()).hexdigest()))
if __name__ == "__main__": main()
