#!/usr/bin/env python3
"""licences.py: data/licences.txt, the notices of all that is in MMBasic.exe, from the sources themselves. The exe carries it (LIST "A:/licences.txt"):
MMBasic's licence and most of the others ask that they go with the program. Run it again when tools/import.py brings a newer library."""
import os, re
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); C = os.environ.get("CMM2") or os.path.join(os.path.dirname(R), "CMM2V1.5")
def text(p):
    for root in (R, C):
        f = os.path.join(root, p)
        if os.path.exists(f): return open(f, encoding="utf-8", errors="replace").read()
    raise SystemExit("not there: " + p)
def comment(p):                                 # a source file's first comment, without its stars or slashes
    s = text(p).lstrip()
    if s.startswith("//"): return "\n".join(l.lstrip("/")[1:] for l in re.match(r"(//[^\n]*\n)+", s).group().splitlines())
    return "\n".join(re.sub(r"^ ?\*( |$)", "", l) for l in re.match(r"/\*+(.*?)\*+/", s, re.S).group(1).splitlines())
def tail(p, a): s = text(p); s = s[s.rindex(a):]; return s.replace("*/", "")
T = "core/Middlewares/Third_Party/"
PARTS = [
 ("MMBasic", "the interpreter, and all that is not named below", lambda: comment("core/Src/MMBasic.c")),
 ("lwIP", "part of the WEB commands", lambda: text("Middlewares/Third_Party/lwip/COPYING")),
 ("libnsgif", "LOAD GIF", lambda: text("Middlewares/Third_Party/libnsgif/COPYING")),
 ("TinyUSB", "the names and layouts of USB devices", lambda: text("Middlewares/Third_Party/tinyusb/LICENSE")),
 ("cJSON", "JSON$", lambda: comment("core/Src/cJSON.c")),
 ("uPNG", "LOAD PNG", lambda: comment("core/Src/upng.c")),
 ("picojpeg", "LOAD JPG", lambda: "picojpeg.c v1.1, public domain, Rich Geldreich. Chris Phoenix made changes to it."),
 ("SDL2", "the window, the sound and the gamepads of MMBasic for Linux", lambda: text("data/licences/SDL2.txt")),
 ("dr_wav, dr_flac, dr_mp3", "PLAY WAV, FLAC and MP3", lambda: tail("core/Inc/dr_flac.h", "ALTERNATIVE 2")),
 ("HxCMOD", "PLAY MODFILE", lambda: comment("core/Src/hxcmod.c")),
 ("ymfm", "PLAY OPL and PLAY MIDI", lambda: comment("core/Src/ymfm/ymfm.h")),
 ("Freedoom", "the instruments and the tune of PLAY MIDI", lambda: comment("core/Src/OPLData.c")),
 ("PicoTTS", "PLAY TTS. Apache License 2.0, whose text is under mbedTLS", lambda: text("data/licences/PicoTTS-NOTICE.txt")),
 ("FreeType", "LOAD FONT of a .ttf file. Portions of this software are copyright The FreeType Project (www.freetype.org). All rights reserved", lambda: text("data/licences/FreeType.txt")),
 ("DejaVu fonts", "the .ttf fonts in the exe, and the printer's", lambda: text("data/licences/DejaVu.txt")),
 ("SQLite", "SQL", lambda: "SQLite is in the public domain (www.sqlite.org)."),
 ("TinyMaix", "NN. Copyright 2022 Sipeed Technology Co., Ltd. Apache License 2.0, whose text is under mbedTLS", lambda: ""),
 ("mbedTLS", "WEB TLS and GIT. The licence chosen here is the Apache License 2.0", lambda: text("Middlewares/Third_Party/mbedtls/LICENSE")),
 ("The certificates of GIT", "from curl's bundle of Mozilla's", lambda: "Licensed under the Mozilla Public License 2.0 (https://mozilla.org/MPL/2.0/)."),
 ("libjpeg", "printing. This software is based in part on the work of the Independent JPEG Group", lambda: text("apps/printer/out/zip/licences/libjpeg-README.txt")),
 ("libpng", "printing", lambda: text("apps/printer/out/zip/licences/libpng-LICENSE.txt")),
 ("MinGW-w64", "the C library's start and its Windows calls", lambda: text("data/licences/MinGW.txt")),
 ("zlib", "printing and GIT", lambda: text("apps/printer/out/zip/licences/zlib-LICENSE.txt")),
]
def main():
    o = ["MMBasic for Windows: the licences of what is in it", ""] + ["  %-26s %s" % (n, w.split(". ")[0]) for n, w, f in PARTS]
    for n, w, f in PARTS: o += ["", "=" * 78, "%s: %s." % (n, w), "=" * 78, "", f().strip("\n")]
    s = "\n".join(l.rstrip() for l in "\n".join(o).splitlines()).replace("\t", "    ") + "\n"
    s = s.replace("\u2018", "'").replace("\u2019", "'").replace("\u201c", '"').replace("\u201d", '"').replace("\u00a9", "(c)").replace("\ufeff", "")
    open(os.path.join(R, "data", "licences.txt"), "w", encoding="latin-1", errors="replace", newline="\r\n").write(s)
    print(len(PARTS), "parts,", len(s), "bytes")
main()
