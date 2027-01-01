#!/usr/bin/env python3
"""Builds MMBasic for Linux (the file mmbasic), on Linux or in WSL: gcc, g++, and SDL2's development files.

    build_linux.py [-j N] [-O0] [file.c ...]     named files only: compiled, not linked

core/ and most of win/ are the same files as for Windows; lin/ has what calls Linux, in place of win/os*.c and win/cpu.S. Between the preprocessor and
the compiler (shared(), below) the shared files are made to fit: a long, which has 32 bits on the CMM2 and on Windows and 64 on Linux, becomes an int,
and the texts that name Windows name Linux. What comes from Linux's own headers stays as it is.
Objects go to a folder in ~/mmb4l-build, each source folder its own."""
import concurrent.futures as cf, glob, hashlib, os, platform, re, subprocess, sys
ROOT = os.path.dirname(os.path.abspath(__file__)); B = os.path.expanduser("~/mmb4l-build/" + hashlib.sha256(ROOT.encode()).hexdigest()[:10]); os.chdir(ROOT)
sys.dont_write_bytecode = True
T = "core/Middlewares/Third_Party/"; ARM = (os.environ.get("MMB_ARCH") or platform.machine()) == "aarch64"
OPT = "-O0" if "-O0" in sys.argv else "-O2"
ARCH = (["-march=armv8-a", "-mno-outline-atomics"] if ARM else ["-m64", "-march=x86-64-v2"]) + "-funsigned-char -fno-strict-aliasing -fwrapv -fcommon -fno-pie -fno-pic -g1 -ffp-contract=off -fno-stack-protector -fvisibility=hidden -fcf-protection=none -U_FORTIFY_SOURCE".split()
if ARM: ARCH.remove("-fcf-protection=none")
INC = ["-iquote", B + "/inc", "-Ilin/sys", "-Iwin/sys", "-Iwin", "-Icore/Inc", "-Icore/Inc/net", "-Icore/Inc/Image", "-Icore/FATFS", "-Icore/Drivers/CMSIS/Include",
       "-Icore/Drivers/CMSIS/Device/ST/STM32H7xx/Include", "-Icore/Drivers/STM32H7xx_HAL_Driver/Inc",
       "-Icore/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy", "-I" + T + "tinyusb/src", "-I" + T + "libnsgif", "-I" + T + "lwip/src/include",
       "-I" + T + "lwip/src/apps/altcp_tls", "-I" + T + "mbedtls/include", "-Icore/Src/net/picomite"]
DEF = "-D_GNU_SOURCE -DUSE_HAL_DRIVER -DSTM32H743xx -DDRFLAC_NO_SIMD -DDR_MP3_NO_SIMD -DCJSON_HIDE_SYMBOLS -DCJSON_NESTING_LIMIT=64 -DCYW43_LWIP=1 -DPICO_CYW43_ARCH_POLL=1 -DPICOMITEWEB_TLS -DMBEDTLS_CONFIG_FILE=<mbedtls_config.h> -DMBEDTLS_SSL_IN_CONTENT_LEN=16384".split()
# as errors: what a 64-bit build would otherwise only show by going wrong. (int64_t is a long here and a long long in the source: the same thing)
WARN = "-w -Werror=implicit-function-declaration -Werror=int-conversion -Werror=return-type -Wno-incompatible-pointer-types".split()
CORE = ["-std=gnu11", OPT] + WARN
SDLC = os.environ.get("MMB_SDL", "/usr") + "/bin/sdl2-config"       # (the SDL that a release is built with has a folder of its own)
def sdl(*a): return subprocess.run([SDLC] + list(a), capture_output=True, text=True, check=True).stdout.split()
LAYER = ARCH + sdl("--cflags") + ["-D_GNU_SOURCE", "-fno-common", "-std=gnu11", OPT, "-Wall", "-Wno-unused-but-set-variable", "-Wno-pointer-to-int-cast", "-Wno-int-to-pointer-cast", "-Wno-misleading-indentation", "-Wno-unused-result", "-Ilin", "-Iwin"]
CXX = ["-std=gnu++17", OPT, "-w", "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics"]
import win_sources as S
MAXE = 6

# ---- the shared files, after the preprocessor ----
STR = r'"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\''
TOKEN = re.compile(STR + r"|\blong\s+long(?:\s+(?:unsigned|signed))?(?:\s+int)?\b|\blong\s+double\b|\blong(?:\s+(?P<sign>unsigned|signed))?(?:\s+int)?\b|(?<![.\w])(?P<n>0[xX][0-9A-Fa-f]+|\d+)(?P<s>[uU]?[lL][uU]?)\b|\btimegm\b")
FORMAT = re.compile(r"(%[-+ #0]*(?:\*|\d+)?(?:\.(?:\*|\d+)?)?)l(?=[diouxXn])")
def token(m):
    t = m.group()
    if t[0] == '"': return FORMAT.sub(r"\1", re.sub(r"\bWindows\b", "Linux", t))
    if t[0] == "'": return t
    if t == "timegm": return "mm_timegm"            # (MMBasic's own, of another type than the C library's)
    if m["n"]: return m["n"] + ("u" if "u" in m["s"].lower() else "")
    return t if re.match(r"long\s+(long|double)", t) else (m["sign"] + " int" if m["sign"] else "int")
def shared(s):
    """each line marker says which file the lines after it are from: those of the system's own headers are left"""
    out = []; ours = True
    for l in s.split("\n"):
        if l.startswith("# "): m = re.match(r'# \d+ "([^"]*)"', l); ours = not m or not m[1].startswith("/") or m[1].startswith(ROOT); out.append(l); continue
        if l.startswith("#pragma"): out.append(l); continue
        out.append(TOKEN.sub(token, l) if ours else l)
    return "\n".join(out)

def jobs():
    """the file, the preprocessor's options, the compiler's, and what it is: core, layer (win/'s shared files), own (lin/)"""
    for f in S.core_files():
        pre = ["-include", "win/pre.h"] + DEF + INC if not f.endswith(".cpp") else INC; opt = CORE if not f.endswith(".cpp") else CXX
        if "/libnsgif/" in f: pre = pre + ["-DGIF_DECODER", "-DNDEBUG", "-include", "Gif.h"]
        if "/net/" in f or "/lwip/" in f or "/mbedtls/" in f: pre = pre + ["-DNDEBUG"] + (["-include", "WebMite_cmm2.h"] if "/net/picomite/" in f else [])
        if f.endswith("/MATHS.c"): opt = opt + ["-fcx-fortran-rules"]
        yield f, pre, opt, "core"
    for f in sorted(glob.glob("win/*.c")):
        if not os.path.basename(f).startswith("os"): yield f, ["-include", "win/pre.h"] + DEF + INC, CORE + ["-fno-common"], "layer"
    for f in ["win/stubs.S"] + sorted(glob.glob("lin/*.c") + glob.glob("lin/*.S")): yield f, [], ["-g1"] if f.endswith(".S") else LAYER, "own"

def made_of(d, cmd):                      # the command, and each file that went into the object with its time and size
    o = [cmd]
    for w in sorted(set(open(d).read().replace("\\\n", " ").split()[1:])): t = os.stat(w); o.append("%s %d %d" % (w, t.st_mtime_ns, t.st_size))
    return "\n".join(o)
def stale(o, d, cmd):
    try: return not os.path.exists(o) or open(o + ".cmd").read() != made_of(d, cmd)
    except OSError: return True
RULES = hashlib.sha256((TOKEN.pattern + FORMAT.pattern + open(__file__, encoding="utf-8").read().split("def token", 1)[1].split("def jobs", 1)[0]).encode()).hexdigest()[:12]
def one(j):
    f, pre, opt, kind = j
    o = os.path.join(B, f.replace("/", "_") + ".o"); d = o[:-2] + ".d"; cc = "g++" if f.endswith(".cpp") else "gcc"; key = " ".join([cc] + ARCH + pre + opt + ([RULES] if kind != "own" else []))
    if not stale(o, d, key): return f, 0, "", o
    if os.path.exists(o): os.remove(o)
    if kind == "own": r = subprocess.run([cc] + opt + ["-MMD", "-MF", d, "-c", f, "-o", o], capture_output=True, text=True, errors="replace")
    else:
        i = o[:-2] + (".ii" if cc == "g++" else ".i")
        r = subprocess.run([cc] + ARCH + opt + pre + ["-MMD", "-MF", d, "-MT", o, "-E", f, "-o", i], capture_output=True, text=True, errors="replace")
        if r.returncode == 0:
            t = shared(open(i, encoding="latin-1", newline="").read()); open(i, "w", encoding="latin-1", newline="").write(t)
            r = subprocess.run([cc] + ARCH + opt + ["-c", i, "-o", o], capture_output=True, text=True, errors="replace")
            if r.returncode == 0: os.remove(i)
    if r.returncode == 0:
        if kind == "core": subprocess.run(["objcopy", "--rename-section", ".data=cdata", "--rename-section", ".bss=cbss", o], check=True)       # (lin/os.c puts these back at a reset)
        open(o + ".cmd", "w").write(made_of(d, key))
    return f, r.returncode, r.stderr, o

def main():
    os.makedirs(B, exist_ok=True); spellings(); generated()
    only = [a for a in sys.argv[1:] if a.endswith((".c", ".cpp", ".S"))]
    js = [j for j in jobs() if not only or any(j[0].endswith(x) for x in only)]
    bad = 0; objs = {"core": [], "layer": [], "own": []}
    with cf.ThreadPoolExecutor(int(sys.argv[sys.argv.index("-j") + 1]) if "-j" in sys.argv else os.cpu_count()) as ex:
        for (f, rc, err, o), j in zip(ex.map(one, js), js):
            objs[j[3]].append(o)
            if rc: bad += 1; print("FAILED", f); print("\n".join("   " + l[:190] for l in list(dict.fromkeys(l for l in err.splitlines() if " error: " in l))[:MAXE]))
            elif err and j[3] == "own": print(err)
    print("%d files, %d failed" % (len(js), bad))
    if bad: return 1
    if only: return 0
    return link(objs)

# MMBasic's own modules (SQL, speech, fonts, NN, GIT, printing), made by tools/apps.py --own for this processor
OWNS = ["git", "nn", "printer", "sql", "ttf", "tts"]; OWN = ["lin/own-%s/%s.o" % ((os.environ.get("MMB_ARCH") or platform.machine()), n) for n in OWNS]
def spellings():
    """the source names some headers with other capitals than they have ("fileIO.h"), which Windows does not mind: each such name a link in inc/"""
    fs = [os.path.join(d, f) for top in ("core", "win", "lin") for d, _, n in os.walk(top) for f in n if f.endswith((".c", ".h", ".cpp"))]
    have = {os.path.basename(f) for f in fs}; low = {}
    for f in fs:
        if f.endswith(".h"): low.setdefault(os.path.basename(f).lower(), f)
    want = {m for f in fs for m in re.findall(r'^[ \t]*#[ \t]*include[ \t]*"([^"/\\]+)"', open(f, encoding="latin-1").read(), re.M)}
    os.makedirs(B + "/inc", exist_ok=True)
    for w in want:
        t = B + "/inc/" + w
        if w not in have and w.lower() in low:
            if not os.path.islink(t) or os.readlink(t) != os.path.abspath(low[w.lower()]):
                if os.path.lexists(t): os.unlink(t)
                os.symlink(os.path.abspath(low[w.lower()]), t)
def generated():
    """as build.py's own_header() and own_files(): win/builtin.h, win/ownfiles.h; and the files themselves"""
    h = "/* made by build.py: the modules in the exe */\n" + "".join("extern const cmm2win_header head_%s; extern char m_%s_text[], m_%s_textend[], m_%s_data[], m_%s_dataend[], m_%s_bss[], m_%s_bssend[];\n" % ((k,) * 7) for k in OWNS)
    h += "static const Own Owns[] = {\n" + "".join('    {"%s", &head_%s, m_%s_text, m_%s_textend, m_%s_data, m_%s_dataend, m_%s_bss, m_%s_bssend},\n' % ((k,) * 8) for k in OWNS) + "    {0}\n};\n"
    fs = sorted(f for d in ("tts/*", "ttf/*", "git/*", "licences.txt") for f in glob.glob("data/" + d))
    n = "/* made by build.py: files that are in the exe, by their names on drive A: */\nstatic const struct { const char *path; int id; } OwnFiles[] = {\n" + "".join('    {"%s", %d},\n' % (f[4:], 100 + i) for i, f in enumerate(fs))
    n += "".join('    {"/%s/%s.%s", 0},\n' % (x, x, "app" if x == "printer" else "mod") for x in OWNS) + "    {0, 0}\n};\n"
    s = "/* made by build_linux.py: the files that are in the program (lin/os.c, OsResource) */\n        .section .note.GNU-stack,\"\",%progbits\n        .section .rodata\n        .balign 16\n        .globl OwnData\nOwnData:\n"
    s += "".join("        .quad %d, f%d, e%d - f%d\n" % (100 + i, i, i, i) for i in range(len(fs))) + "        .quad 1, icon, 16384\n        .quad 2, png, epng - png\n        .quad 0, 0, 0\n"
    s += '        .balign 16\nicon:   .incbin "%s"\n' % os.path.abspath("lin/icon64.argb")
    s += '        .balign 16\npng:    .incbin "%s"\nepng:   .byte 0\n' % os.path.abspath("lin/mmbasic.png")
    s += "".join('        .balign 16\nf%d:     .incbin "%s"\ne%d:     .byte 0\n' % (i, os.path.abspath(f), i) for i, f in enumerate(fs))
    for p, t in (("win/builtin.h", h), ("win/ownfiles.h", n), (B + "/data.S", s)):
        if not os.path.exists(p) or open(p, newline="").read().replace("\r\n", "\n") != t: open(p, "w", newline="\n").write(t)
def script(own):
    """The linker's own script, but with the firmware's variables (cdata, cbss with the common ones) and each module's together, for lin/os.c and win/app.c"""
    s = subprocess.run(["ld", "--verbose"], capture_output=True, text=True, check=True).stdout.split("==================================================")[1]
    if s.count("*(COMMON)") != 1: sys.exit("ld's script is not as this knows it")
    s = s.replace("*(COMMON)", ""); i = s.index("  __bss_start = .;"); d = b = t = ""
    for n in OWNS if own else []:
        t += "  .m_%s_t : ALIGN(4096) { m_%s_text = .; *(.m_%s_t) . = ALIGN(16); m_%s_textend = .; }\n" % (n, n, n, n)
        d += "  .m_%s_d : ALIGN(64) { m_%s_data = .; *(.m_%s_d) . = ALIGN(16); m_%s_dataend = .; }\n" % (n, n, n, n)
        b += "  .m_%s_b : ALIGN(64) { m_%s_bss = .; *(.m_%s_b) . = ALIGN(16); m_%s_bssend = .; }\n" % (n, n, n, n)
    d += "  cdata : ALIGN(64) { __start_cdata = .; *(cdata) . = ALIGN(64); __stop_cdata = .; }\n"
    b += "  .d2bss : ALIGN(64) { _sd2bss = .; *(.d2bss) . = ALIGN(8); _ed2bss = .; }\n  cbss : ALIGN(64) { __start_cbss = .; *(cbss) *(COMMON) . = ALIGN(64); __stop_cbss = .; }\n"
    e = s.index("  .bss ", i); s = s[:i] + d + s[i:e] + b + s[e:]
    j = s.index("  .fini "); s = s[:j] + t + s[j:]
    open(B + "/mm.ld", "w").write(s)
def renamed(objs):
    """the shared files have names that Linux's libraries have too (a variable mmap, a function error...): theirs become mm_NAME, in all of them"""
    libs = [subprocess.run(["gcc", "-print-file-name=" + n], capture_output=True, text=True).stdout.strip() for n in ("libc.so.6", "libm.so.6")]
    theirs = {l.split()[-1].split("@")[0] for l in subprocess.run(["nm", "-D", "--defined-only"] + libs, capture_output=True, text=True, check=True).stdout.splitlines() if len(l.split()) == 3}
    ours, uses, o = set(), {}, None
    for l in subprocess.run(["nm", "-A", "@" + B + "/shared.txt"], capture_output=True, text=True, check=True).stdout.splitlines():
        o, r = l.split(":", 1); f = r.split()
        if len(f) == 3 and f[1] in "TDBCRVW": ours.add(f[2])
        if f[-2] in "TDBCRVWU": uses.setdefault(f[-1], set()).add(o)
    both = sorted(ours & theirs); open(B + "/rename.txt", "w").write("".join("%s mm_%s\n" % (n, n) for n in both)); todo = set().union(*(uses[n] for n in both))
    def one(o):
        if o not in todo: return o
        subprocess.run(["objcopy", "--redefine-syms=" + B + "/rename.txt", o, o[:-2] + ".mm.o"], check=True); return o[:-2] + ".mm.o"
    print("renamed: " + " ".join(both))
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex: return list(ex.map(one, objs))
OLD = "fmod atan2f log10f sqrtf __isoc23_strtol __isoc23_strtoll __isoc23_strtoul __isoc23_strtoull __isoc23_sscanf arc4random acosf asinf fmodf __isoc23_vsscanf __isoc23_fscanf strlcpy strlcat wcslcpy wcslcat".split(); NEEDS = (2, 35)      # lin/old.c
def link(objs):
    own = [o for o in OWN if os.path.exists(o)]
    if own and len(own) != len(OWN): sys.exit("not all of the 6 modules are there: " + " ".join(own))
    open(B + "/shared.txt", "w").write("\n".join(objs["core"] + objs["layer"])); shared_objs = renamed(objs["core"] + objs["layer"])
    script(own)
    if not own: print("(without its modules: tools/apps.py --own makes them)")
    subprocess.run(["gcc", "-c", B + "/data.S", "-o", B + "/data.o"], check=True)
    open(B + "/objs.txt", "w").write("\n".join(shared_objs + objs["own"] + own + [B + "/data.o"]))
    exe = B + "/mmbasic"
    r = subprocess.run(["g++"] + ARCH + ["-no-pie", "-o", exe, "@" + B + "/objs.txt", "-static-libgcc", "-static-libstdc++"] + ["-Wl,--wrap=" + n for n in OLD] + ["-Wl,-T," + B + "/mm.ld",
        "-Wl,-Ttext-segment=0x10000000,-z,norelro,-z,noexecstack,-Map=" + B + "/mmbasic.map"] + ([] if own else ["-Wl,--unresolved-symbols=ignore-all"] if "--try" in sys.argv else []) + LIBS, capture_output=True, text=True, errors="replace")
    if r.returncode:
        u = {}
        for l in r.stderr.splitlines():
            m = re.search(r"undefined reference to [`'](\S+?)'", l)
            if m: u.setdefault(m.group(1), set()).add(re.sub(r".*/", "", re.sub(r":.*", "", l.split("ld: ")[-1])).replace(".c", ""))
        print("%d undefined" % len(u)); print("\n".join("%-34s %s" % (k, " ".join(sorted(v))[:90]) for k, v in sorted(u.items())))
        print("\n".join(l for l in r.stderr.splitlines() if "undefined" not in l and "in function" not in l and "more undefined" not in l)[:3000])
        return 1
    subprocess.run(["cp", exe, os.path.join(ROOT, "mmbasic.new")], check=True); os.replace(os.path.join(ROOT, "mmbasic.new"), os.path.join(ROOT, "mmbasic")); print("mmbasic %d bytes" % os.path.getsize(exe))
    v = [(tuple(int(x) for x in m[0].split(".")), m[1]) for m in re.findall(r"GLIBC_([\d.]+)\)?\s+(\w+)", subprocess.run(["objdump", "-T", exe], capture_output=True, text=True, check=True).stdout)]; new = sorted({n for a, n in v if a > NEEDS})
    print("needs glibc %d.%d or later" % max(a for a, n in v)[:2] + (": more than %d.%d, for %s (lin/old.c)" % (NEEDS + (" ".join(new),)) if new else "")); return 0
LIBS = sdl("--static-libs" if "MMB_SDL" in os.environ else "--libs") + ["-lm", "-lpthread", "-ldl"]
if __name__ == "__main__": sys.exit(main())
