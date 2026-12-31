#!/usr/bin/env python3
"""Builds MMBasic.exe: run by WSL's python3 (build.cmd does it), with gcc-mingw-w64-x86-64 and g++-mingw-w64-x86-64.

    build.py [-j N] [-O0] [file.c ...]     named files only: compiled, not linked
Objects go to a folder in ~/mmb4w-build, out of Dropbox's way: each source folder has its own there. Once they shared one, and an older file's
object was then taken from the other source."""
import concurrent.futures as cf, glob, hashlib, os, subprocess, sys
ROOT = os.path.dirname(os.path.abspath(__file__)); B = os.path.expanduser("~/mmb4w-build/" + hashlib.sha256(ROOT.encode()).hexdigest()[:10]); os.chdir(ROOT)
P = "x86_64-w64-mingw32-"; T = "core/Middlewares/Third_Party/"
OPT = "-O0" if "-O0" in sys.argv else "-O2"
ARCH = "-m64 -march=x86-64-v2 -funsigned-char -fno-strict-aliasing -fwrapv -mno-ms-bitfields -fcommon -g1".split()
INC = ["-Iwin/sys", "-Iwin", "-Icore/Inc", "-Icore/Inc/net", "-Icore/Inc/Image", "-Icore/FATFS", "-Icore/Drivers/CMSIS/Include",
       "-Icore/Drivers/CMSIS/Device/ST/STM32H7xx/Include", "-Icore/Drivers/STM32H7xx_HAL_Driver/Inc",
       "-Icore/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy", "-I" + T + "tinyusb/src", "-I" + T + "libnsgif", "-I" + T + "lwip/src/include",
       "-I" + T + "lwip/src/apps/altcp_tls", "-I" + T + "mbedtls/include", "-Icore/Src/net/picomite"]
DEF = "-DUSE_HAL_DRIVER -DSTM32H743xx -D__USE_MINGW_ANSI_STDIO=1 -DDRFLAC_NO_SIMD -DDR_MP3_NO_SIMD -DCJSON_HIDE_SYMBOLS -DCJSON_NESTING_LIMIT=64 -DCYW43_LWIP=1 -DPICO_CYW43_ARCH_POLL=1 -DPICOMITEWEB_TLS -DMBEDTLS_CONFIG_FILE=<mbedtls_config.h> -DMBEDTLS_SSL_IN_CONTENT_LEN=16384".split()
# as errors: what a 64-bit build would otherwise only show by going wrong
WARN = "-w -Werror=implicit-function-declaration -Werror=int-conversion -Werror=return-type".split()
CORE = ARCH + ["-std=gnu11", OPT] + WARN + ["-include", "win/pre.h"] + DEF + INC
LAYER = ARCH + ["-fno-common", "-std=gnu11", OPT, "-Wall", "-Wno-unused-but-set-variable", "-Wno-pointer-to-int-cast", "-Wno-int-to-pointer-cast"]
CXX = ARCH + ["-std=gnu++17", OPT, "-w", "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics"] + INC
import win_sources as S
MAXE = 6

def jobs():
    for f in S.core_files(): 
        extra = []
        if "/libnsgif/" in f: extra = ["-DGIF_DECODER", "-DNDEBUG", "-include", "Gif.h"]
        if "/net/" in f or "/lwip/" in f or "/mbedtls/" in f: extra = ["-DNDEBUG"] + (["-include", "WebMite_cmm2.h"] if "/net/picomite/" in f else [])
        if f.endswith("/MATHS.c"): extra = ["-fcx-fortran-rules"]
        yield f, ([P + "g++"] + CXX if f.endswith(".cpp") else [P + "gcc"] + CORE + extra), True
    for f in sorted(glob.glob("win/*.c")):
        name = os.path.basename(f)
        yield f, [P + "gcc"] + (LAYER + ["-Iwin"] if name.startswith("os") else CORE + ["-fno-common"]), False
    for f in sorted(glob.glob("win/*.cpp")): yield f, [P + "g++"] + ARCH + ["-std=gnu++17", OPT, "-Wall", "-Wno-cast-function-type", "-fno-exceptions", "-fno-rtti"], False
    for f in sorted(glob.glob("win/*.S")): yield f, [P + "gcc", "-m64", "-g1"], False

def made_of(d, cmd):                      # the command, and each file that went into the object with its time and size: any change counts, also to an older file
    o = [cmd]
    for w in sorted(set(open(d).read().replace("\\\n", " ").split()[1:])): t = os.stat(w); o.append("%s %d %d" % (w, t.st_mtime_ns, t.st_size))
    return "\n".join(o)

def stale(o, d, cmd):
    try: return not os.path.exists(o) or open(o + ".cmd").read() != made_of(d, cmd)
    except OSError: return True

def one(j):
    f, cmd, core = j
    o = os.path.join(B, f.replace("/", "_") + ".o"); d = o[:-2] + ".d"
    full = cmd + ["-MMD", "-MF", d, "-c", f, "-o", o]; key = " ".join(full)
    if not stale(o, d, key): return f, 0, "", o
    if os.path.exists(o): os.remove(o)
    r = subprocess.run(full, capture_output=True, text=True, errors="replace")
    if r.returncode == 0:
        if core:            # the firmware's variables apart from the layer's: os.c puts them back at a reset
            subprocess.run([P + "objcopy", "--rename-section", ".data=.cdata", "--rename-section", ".bss=.cbss", o], check=True)
        open(o + ".cmd", "w").write(made_of(d, key))
    return f, r.returncode, r.stderr, o

# MMBasic's own modules (SQL, speech, fonts, NN, GIT, printing), made by tools/apps.py --own: each with sections of its own (win/app.c)
OWN = sorted(glob.glob("own/*.o"))
if len(OWN) != 6: sys.exit("own/ has %d of the 6 modules: python tools/apps.py --own" % len(OWN))
def own_header():
    n = [os.path.basename(o)[:-2] for o in OWN]
    h = "/* made by build.py: the modules in the exe */\n" + "".join("extern const cmm2win_header head_%s; extern char m_%s_text[], m_%s_textend[], m_%s_data[], m_%s_dataend[], m_%s_bss[], m_%s_bssend[];\n" % ((k,) * 7) for k in n)
    h += "static const Own Owns[] = {\n" + "".join('    {"%s", &head_%s, m_%s_text, m_%s_textend, m_%s_data, m_%s_dataend, m_%s_bss, m_%s_bssend},\n' % ((k,) * 8) for k in n) + "    {0}\n};\n"
    if not os.path.exists("win/builtin.h") or open("win/builtin.h").read() != h: open("win/builtin.h", "w", newline="\n").write(h)
def own_files():
    """what the modules read, from data/: in the exe, and read from there when drive A: has no such file (win/fat.c)"""
    fs = sorted(f for d in ("tts/*", "ttf/*", "git/*", "licences.txt") for f in glob.glob("data/" + d)); mods = [os.path.basename(o)[:-2] for o in OWN]
    h = "/* made by build.py: files that are in the exe, by their names on drive A: */\nstatic const struct { const char *path; int id; } OwnFiles[] = {\n" + "".join('    {"%s", %d},\n' % (f[4:], 100 + i) for i, f in enumerate(fs))
    h += "".join('    {"/%s/%s.%s", 0},\n' % (n, n, "app" if n == "printer" else "mod") for n in mods) + "    {0, 0}\n};\n"
    if not os.path.exists("win/ownfiles.h") or open("win/ownfiles.h").read() != h: open("win/ownfiles.h", "w", newline="\n").write(h)
    open(B + "/data.rc", "w").write(open("win/mmbasic.rc").read() + "\n" + "".join('%d RCDATA "%s"\n' % (100 + i, os.path.abspath(f)) for i, f in enumerate(fs)))
def script():
    """The linker's own script, but the firmware's common variables with its zeroed ones, for os.c to clear at a reset"""
    s = subprocess.run([P + "ld", "--verbose"], capture_output=True, text=True, check=True).stdout.split("==================================================")[1]
    i = s.index("*(COMMON)"); s = s[:i] + s[i + 9:]
    j = s.rindex("  .bss ", 0, i); s = s[:j] + "  .cbss BLOCK(__section_alignment__) (NOLOAD) :\n  {\n    *(.cbss)\n    *(COMMON)\n  }\n  .d2bss BLOCK(__section_alignment__) :\n  {\n    _sd2bss = . ;\n    *(.d2bss)\n    . = ALIGN(8);\n    _ed2bss = . ;\n  }\n" + s[j:]     # (.d2bss: main() clears it, as on a CMM2)
    m = ""
    for o in OWN:
        n = os.path.basename(o)[:-2]
        for c, w, x in (("t", "text", ""), ("d", "data", ""), ("b", "bss", " (NOLOAD)")): m += "  .m_%s_%s BLOCK(__section_alignment__)%s :\n  {\n    m_%s_%s = . ;\n    *(.m_%s_%s)\n    . = ALIGN(16);\n    m_%s_%send = . ;\n  }\n" % (n, c, x, n, w, n, c, n, w)
    j = s.rindex("  .cbss BLOCK", 0, s.index("*(.cbss)")); s = s[:j] + m + s[j:]
    open(B + "/mm.ld", "w").write(s)

def main():
    os.makedirs(B, exist_ok=True)
    only = [a for a in sys.argv[1:] if a.endswith((".c", ".cpp", ".S"))]
    own_header(); own_files()
    js = [j for j in jobs() if not only or any(j[0].endswith(x) for x in only)]
    bad = 0; objs = []
    with cf.ThreadPoolExecutor(int(sys.argv[sys.argv.index("-j") + 1]) if "-j" in sys.argv else os.cpu_count()) as ex:
        for f, rc, err, o in ex.map(one, js):
            objs.append(o)
            if rc: bad += 1; print("FAILED", f); print("\n".join("   " + l[:190] for l in list(dict.fromkeys(l for l in err.splitlines() if "error" in l))[:MAXE]))
            elif err and f.startswith("win/"): print(err)
    print("%d files, %d failed" % (len(js), bad))
    if bad: return 1
    if only: return 0
    open(B + "/objs.txt", "w").write("\n".join(objs))
    exe = B + "/MMBasic.exe"; script()
    subprocess.run([P + "windres", "-Iwin", B + "/data.rc", B + "/rc.o"], check=True)
    r = subprocess.run([P + "g++", "-m64", "-static", "-mwindows", "-o", exe, "@" + B + "/objs.txt"] + OWN + [B + "/rc.o", "-Wl,-T," + B + "/mm.ld",
        "-Wl,--image-base,0x10000000,--disable-dynamicbase,--disable-high-entropy-va,--disable-reloc-section,-Map=" + B + "/MMBasic.map"] + S.LIBS,
        capture_output=True, text=True, errors="replace")
    if r.returncode:
        import re
        u = {}
        for l in r.stderr.splitlines():
            m = re.search(r"undefined reference to [`'](\S+?)'", l)
            if m: u.setdefault(m.group(1), set()).add(re.sub(r".*/", "", re.sub(r":.*", "", l.split("ld: ")[-1])).replace(".c", ""))
        print("%d undefined" % len(u)); print("\n".join("%-34s %s" % (k, " ".join(sorted(v))[:90]) for k, v in sorted(u.items())))
        print("\n".join(l for l in r.stderr.splitlines() if "undefined" not in l and "in function" not in l and "more undefined" not in l)[:3000])
        return 1
    for to in ROOT, os.path.dirname(B): subprocess.run(["cp", exe, os.path.join(to, "MMBasic.exe")], check=True)       # (the second: for names.sh, run.sh and dbg.sh)
    print("MMBasic.exe %d bytes" % os.path.getsize(exe)); return 0
if __name__ == "__main__": sys.exit(main())
