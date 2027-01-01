#!/usr/bin/env python3
"""build.py OUT.app SOURCE.c|.cpp|.o [...]   with the options of the CMM2's tools/sdk/build.py, whose place it takes: a program (or, --module
or --user, a module) for MMBasic for Windows from the same sources. OUT.app is a 64-bit image, for RUN "name.app"; the CMM2's
programs are ARM code, and each machine refuses the other's.
MMB4L=1 in the environment, or no compiler for Windows here: for MMBasic for Linux, with this computer's own gcc (its processor's, then): an ELF
program at the same place, its C library Linux's. linux/ has what is different.
    --builtin NAME      OUT.o instead: a module or program for the exe itself (MMB4W/build.py links it), its head called head_NAME
Run on Windows it runs itself in WSL, where the compiler is (gcc-mingw-w64-x86-64). The objects go to ~/mmb4w-build/sdk.
What the CMM2's options say of its memory (--base, --g2, --vram, --axi, --itcm, --xip, --fixed) is taken and left."""
import argparse, concurrent.futures as cf, hashlib, os, platform, re, shutil, subprocess, sys, zlib
SDK = os.path.dirname(os.path.abspath(__file__)); P = "x86_64-w64-mingw32-"
LINUX = os.name != "nt" and (bool(os.environ.get("MMB4L")) or not shutil.which(P + "gcc")); ARM64 = (os.environ.get("MMB_ARCH") or platform.machine()) == "aarch64"
if LINUX: P = ""
def wsl(a):
    m = re.match(r"^(-I|--cflag=-include|--cflag=-I|--sources=)?([A-Za-z]):[\\/](.*)$", a, re.S)
    return "%s/mnt/%s/%s" % (m[1] or "", m[2].lower(), m[3].replace("\\", "/")) if m else a if a.startswith("-") else a.replace("\\", "/")
if os.name == "nt":
    env = dict(os.environ, MSYS_NO_PATHCONV="1")
    sys.exit(subprocess.run(["wsl.exe", "-d", "Ubuntu", "--cd", os.getcwd(), "--", "python3", wsl(os.path.abspath(__file__))] + [wsl(a) for a in sys.argv[1:]], env=env).returncode)
ap = argparse.ArgumentParser()
ap.add_argument("out"); ap.add_argument("sources", nargs="*"); ap.add_argument("--sources", dest="listfile"); ap.add_argument("--builtin")
for o in ("base", "xip-base"): ap.add_argument("--" + o)
for o, d in (("stack", "0"), ("heap", "0"), ("api", "1"), ("libc", "nano")): ap.add_argument("--" + o, default=d)
for o in ("g2", "vram", "pages", "fixed", "module", "user", "xip"): ap.add_argument("--" + o, action="store_true")
for o in ("axi", "itcm", "cflag", "cxxflag", "ldflag"): ap.add_argument("--" + o, action="append", default=[])
ap.add_argument("--no-printf-float", action="store_true"); ap.add_argument("-I", dest="incs", action="append", default=[]); ap.add_argument("-j", dest="jobs", type=int, default=os.cpu_count())
LIB = __name__ != "__main__" or "--gcc" in sys.argv     # imported (apps/browser, apps/cc): only its names are wanted
a = ap.parse_args(["lib.o"] if LIB else None); module = a.module or a.user; api = max(int(a.api, 0), 20 if a.user else 1)
HOME = os.path.expanduser("~/mmb4l-build" if LINUX else "~/mmb4w-build")
B = os.path.join(HOME, "sdk", hashlib.md5(os.path.abspath(a.out).encode()).hexdigest()[:10]); os.makedirs(B, exist_ok=True)
q = lambda *c: subprocess.run(c, capture_output=True, text=True, check=True).stdout.strip()
GI = q(P + "gcc", "-print-file-name=include"); V = os.path.dirname(GI)
MI = "/usr/x86_64-w64-mingw32/include"
if LINUX:       # (where this computer's compiler looks, with linux/ and include/ before it)
    def looks(x): return [os.path.normpath(l.strip()) for l in subprocess.run(["gcc", "-E", "-x", x, "-v", "/dev/null"], capture_output=True, text=True).stderr.split("<...> search starts here:")[1].split("End of search")[0].splitlines() if l.strip()]
    CDIRS = looks("c"); XDIRS = [d for d in looks("c++") if d not in CDIRS]
    ISYS = lambda cxx: ["-nostdinc"] + (["-nostdinc++"] if cxx else []) + sum((["-isystem", d] for d in (XDIRS if cxx else []) + [SDK + "/linux", SDK + "/include"] + CDIRS), [])
else: ISYS = lambda cxx: ["-nostdinc"] + (["-nostdinc++"] + sum((["-isystem", V + "/include/c++" + x] for x in ("", "/x86_64-w64-mingw32", "/backward")), []) if cxx else []) + \
    sum((["-isystem", d] for d in (SDK + "/include", GI, V + "/include-fixed", MI)), [])
NOWIN = "-U_WIN32 -U__WIN32 -U__WIN32__ -UWIN32 -U_WIN64 -U__WIN64 -U__WIN64__ -UWIN64 -U__MINGW32__ -U__MINGW64__ -U__MSVCRT__ -UWINNT -U__WINNT -U__WINNT__".split()
FLAGS = ["-m64", "-march=x86-64-v2", "-O2", "-g1", "-Wall", "-Wno-pointer-to-int-cast", "-Wno-int-to-pointer-cast", "-funsigned-char", "-mno-ms-bitfields", "-mcmodel=small", "-ffunction-sections", "-fdata-sections",
         "-fno-exceptions", "-fno-asynchronous-unwind-tables", "-DCMM2_WINDOWS=1", "-D__USE_MINGW_ANSI_STDIO=1", "-D_CRT_SECURE_NO_WARNINGS", "-D__NEWLIB__=4", "-D__NEWLIB_MINOR__=4", "-D__GNUC_PREREQ(a,b)=(__GNUC__*100+__GNUC_MINOR__>=(a)*100+(b))"] + NOWIN + ["-I", SDK, "-I", os.path.join(os.path.dirname(os.path.dirname(SDK)), "Inc")]
if LINUX:       # (a long has 32 bits: longs() below; and a program does not find that it is on Linux)
    FLAGS = [f for f in FLAGS if f not in NOWIN and f not in ("-mno-ms-bitfields", "-fno-asynchronous-unwind-tables") and not (ARM64 and f in ("-m64", "-march=x86-64-v2", "-mcmodel=small"))] + (["-march=armv8-a", "-mno-outline-atomics", "-ffp-contract=off", "-U__ARM_NEON", "-U__ARM_NEON__", "-DMP3DEC_GENERIC"] if ARM64 else []) + ["-fno-asynchronous-unwind-tables", "-fno-unwind-tables"] + \
        ["-fno-pie", "-fno-pic", "-fno-stack-protector", "-fno-stack-clash-protection", "-U_FORTIFY_SOURCE", "-fno-strict-aliasing", "-Wno-incompatible-pointer-types", "-Wno-format"] + (["-fpermissive"] if int(q("gcc", "-dumpversion").split(".")[0]) > 13 else []) + ["-Wno-builtin-declaration-mismatch", "-D_iobuf=_IO_FILE", "-DCMM2_LINUX=1"] + \
        ([] if ARM64 else ["-fcf-protection=none"]) + "-U__linux__ -U__linux -Ulinux -U__gnu_linux__ -U__unix__ -U__unix -Uunix -U__LP64__ -U_LP64 -U__LONG_MAX__ -D__LONG_MAX__=0x7fffffff -U__SIZEOF_LONG__ -D__SIZEOF_LONG__=4".split() + \
        ["-DCMM2W_OUT_%s_h_X" % n for n in ("stdlib", "string", "time", "wchar", "strings")]
if module: FLAGS += ["-DCMM2_MODULE"]
C = FLAGS + ["-std=gnu11"]; X = FLAGS + ["-std=gnu++14", "-fno-rtti", "-fno-threadsafe-statics", "-fpermissive", "-w"]
heads = ["-DCMM2_HEAD=" + ("head_" + a.builtin if a.builtin else "cmm2_app"), "-DCMM2_API=%d" % api, "-DCMM2_KIND=%d" % (2 if module else 1), "-DCMM2_FLAGS=%d" % (4 if a.pages else 0),
         "-DCMM2_STACK=%d" % int(a.stack, 0), "-DCMM2_HEAP=%d" % int(a.heap, 0)] + (["-DCMM2_BUILTIN"] if a.builtin else [])
srcs = list(a.sources) + ([l.strip() for l in open(a.listfile) if l.strip() and not l.startswith("#")] if a.listfile else [])
srcs = [wsl(s) for s in srcs]
mine = [os.path.join(SDK, f) for f in (("crt0.c", "syscalls.c", "libc.c", "linux/linux.c", "linux/sjlj.S") if LINUX else ("crt0.c", "syscalls.c", "libc.c", "sjlj.S"))] + ([os.path.join(SDK, "userlib.c")] if a.user else [])
isx = lambda s: s.lower().endswith((".cpp", ".cc", ".cxx"))
cxx = any(isx(s) for s in srcs)
if LINUX and cxx: mine.append(os.path.join(SDK, "linux/cxx.c"))
sys.path.insert(0, SDK); import arm
STRS = r'"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\''
LONG = re.compile(STRS + r"|\blong\s+long(?:\s+(?:unsigned|signed))?(?:\s+int)?\b|\blong\s+double\b|\b(?:int\s+)?long(?:\s+(?P<sign>unsigned|signed))?(?:\s+int)?\b|(?<![.\w])(?P<n>0[xX][0-9A-Fa-f]+|\d+)(?P<s>[uU]?[lL][uU]?)\b")
def longs(s):
    """Linux: after the preprocessor a long of the program's is an int (32 bits, as on the CMM2 and on Windows); what is from the system's own headers stays"""
    def f(m):
        t = m.group()
        if t[0] in "\"'" or re.match(r"long\s+(long|double)", t): return t
        if m["n"]: return m["n"] + ("u" if "u" in m["s"].lower() else "")
        return m["sign"] + " int" if m["sign"] else "int"
    out = []; ours = True; name = ""
    for l in s.split("\n"):
        if l.startswith("# "): m = re.match(r'# \d+ "([^"]*)"', l); name = m[1] if m else name; ours = not name.startswith("/usr/"); out.append(l)
        elif l.startswith("#"): out.append(l)
        elif ours: out.append(LONG.sub(f, l))
        elif name.endswith("bits/types.h"): out.append(re.sub(r"^((?:__extension__ )?typedef (?:signed |unsigned )?long) int (__u?int64_t|__time_t);", r"\1 long int \2;", l))
        else: out.append(l)
    return "\n".join(out)
def compiled(cmd, src, o, own=False):
    """cmd (its last words: the source, -o, the object): first the preprocessor, then arm.py's part (registers, ARM instructions), then the compiler. Its code and messages"""
    x = isx(src); i = o[:-2] + (".ii" if x else ".i"); k = cmd.index("-c")
    r = subprocess.run(cmd[:k] + ["-E"] + cmd[k + 1:-3] + (["-MT", o] if "-MF" in cmd else []) + [src, "-o", i], capture_output=True, text=True, errors="replace")
    if r.returncode: return r.returncode, r.stderr
    t = open(i, encoding="latin-1", newline="").read(); bad = None
    if not own: t, bad = arm.translate(t, x)
    if bad: return 1, "\n".join(bad)
    if LINUX: t = longs(t)
    open(i, "w", encoding="latin-1", newline="").write(t)
    c = []; skip = 0                             # (what was the preprocessor's is done with)
    for w in cmd[:-3]:
        if skip: skip -= 1
        elif w in ("-MF", "-MT", "-isystem", "-include", "-I", "-iquote", "-D", "-U"): skip = 1
        elif not re.match(r"-MMD$|-MD$|-MP$|-nostdinc|-I|-D|-U|-include.", w): c.append(w)
    r2 = subprocess.run(c + [i, "-o", o], capture_output=True, text=True, errors="replace"); os.remove(i)
    return r2.returncode, r.stderr + r2.stderr
def job(s):
    if s.endswith(".o"): return s, 0, "", s
    o = os.path.join(B, os.path.splitext(os.path.basename(s))[0] + "_" + hashlib.md5(os.path.abspath(s).encode()).hexdigest()[:8] + ".o"); d = o[:-2] + ".d"
    own = s in mine
    cmd = [P + "gcc", "-c"] + ([] if ARM64 else ["-m64"]) if s.lower().endswith(".s") else ([P + "g++"] + X + a.cxxflag if isx(s) else [P + "gcc"] + C) + ([] if own else a.cflag + ["-I" + i for i in a.incs]) + ISYS(isx(s)) + \
        (heads if s.endswith("crt0.c") else []) + (["-DCMM2_USERLIB"] if a.user and own else []) + (["-fno-builtin", "-fno-tree-loop-distribute-patterns", "-Wno-attributes"] + (["-Wno-array-bounds"] if LINUX else []) if s.endswith(("libc.c", "linux.c")) and own else []) + ["-MMD", "-MF", d, "-c"]
    cmd += [s, "-o", o]; key = "\n".join(cmd)
    # an object is good while its command and the dates of all it was made from are the same (the same, not older: a header may go back to an earlier one)
    def dates():
        deps = open(d).read().replace("\\\n", " ").split(".o:", 1)[-1].replace("\\ ", "\0").split() if os.path.exists(d) else [s]
        return "".join("\n%s %d" % (x, os.path.getmtime(x) if os.path.exists(x) else 0) for x in sorted({x.replace("\0", " ") for x in deps} | {SDK + "/arm.py"} | ({SDK + "/build.py"} if LINUX else set())))
    if os.path.exists(o) and os.path.exists(o + ".cmd") and open(o + ".cmd").read() == key + dates(): return s, 0, "", o
    if s.lower().endswith(".s") or (own and not LINUX): r = subprocess.run(cmd, capture_output=True, text=True, errors="replace"); rc, err = r.returncode, r.stderr
    else: rc, err = compiled(cmd, s, o, own)
    if not rc: open(o + ".cmd", "w").write(key + dates())
    return s, rc, err, o
EXE = ""
# what an app's make.py takes from the CMM2's build.py when it compiles some of its files itself
GCC = os.path.join(SDK, "gcc.py"); CFLAGS = C + ["-ffp-contract=off"]; NANO = ISYS(False)
def objname(d, src): return os.path.join(d, os.path.splitext(os.path.basename(src))[0] + "_" + hashlib.md5(os.path.abspath(src).encode()).hexdigest()[:8] + ".o")
def stale(o):
    d = o[:-2] + ".d"
    if not os.path.exists(o) or not os.path.exists(d): return True
    t = os.path.getmtime(o)
    return any(not os.path.exists(x.replace("\0", " ")) or os.path.getmtime(x.replace("\0", " ")) > t for x in open(d).read().replace("\\\n", " ").split(".o:", 1)[-1].replace("\\ ", "\0").split())

def main():
    objs, bad = [], []
    if LINUX and not a.builtin:         # (a library that only says there is a host_snprintf)
        open(os.path.join(B, "host.c"), "w").write("int host_snprintf(void) { return 0; }\n"); subprocess.run(["gcc", "-shared", "-nostdlib", "-Wl,-soname,host", "-o", os.path.join(B, "host.so"), os.path.join(B, "host.c")], check=True)
    with cf.ThreadPoolExecutor(a.jobs) as ex:
        for s, rc, err, o in ex.map(job, mine + srcs):
            objs.append(o)
            if rc: bad.append(s); print("FAILED", s); print("\n".join(list(dict.fromkeys(l[:230] for l in err.splitlines() if "error" in l or "undefined" in l))[:12]))
            elif err and s in mine: print(err[:3000])
    if bad: sys.exit("%d of %d failed" % (len(bad), len(objs)))
    # a routine of the library that the program has too: the program's is the one (on the CMM2 the library is an archive), the library's own calls keep theirs
    names = lambda o: {l.split()[2] for l in q(P + "nm", "-g", "--defined-only", *o).splitlines() if len(l.split()) == 3 and l.split()[1] in "TDBRC"}
    lib = [o for o in objs[:len(mine)] if not os.path.basename(o).startswith("crt0")]; theirs = names(objs[len(mine):])
    for o in lib:
        both = names([o]) & theirs
        if both: objs[objs.index(o)] = o[:-2] + "_own.o"; subprocess.run([P + "objcopy"] + sum((["--redefine-sym", "%s=cmm2lib_%s" % (n, n)] for n in both), []) + [o, o[:-2] + "_own.o"], check=True)
    rsp = os.path.join(B, "objs.rsp"); open(rsp, "w").write("\n".join('"%s"' % o for o in objs))
    # a weak routine (__attribute__((weak))) that nothing else defines: a Windows object has it under another name, which ld does not follow
    weak, strong = {}, set()
    for l in q(P + "nm", "-g", "--defined-only", "@" + rsp).splitlines():
        f = l.split()
        if len(f) != 3: continue
        m = re.match(r"\.weak\.(.+)\.[^.]*$", f[2])
        if LINUX: continue
        if m: weak.setdefault(m[1], f[2])
        else: strong.add(f[2])
    DEFS = ["--defsym=%s=%s" % (k, v) for k, v in weak.items() if k not in strong]
    LIBS = ["-lmingwex", "-lmsvcrt", "-lgcc"] + (["-lgcc_eh"] if cxx else []) + ["-lkernel32"]
    if a.builtin:                       # one object, all its names its own but the head's, in sections of its own: win/app.c puts its variables back at each start
        n = a.builtin; tmp = os.path.join(B, "all.o")
        subprocess.run([P + "ld", "-r", "-o", tmp, "@" + rsp] + DEFS, check=True)
        secs = [l.split()[1] for l in q(P + "objdump", "-h", tmp).splitlines() if re.match(r"\s*\d+ ", l)]; ren = []
        for s in secs:
            for old, new in ((".text", "t"), (".data", "d"), (".bss", "b")):
                if s == old or s.startswith(old + "$") or (s.startswith(old + ".") and s != ".data.rel.ro"): ren += ["--rename-section", "%s=.m_%s_%s" % (s, n, new)]
        subprocess.run([P + "objcopy", "--keep-global-symbol=head_" + n] + ren + [tmp, a.out], check=True); print("%s: %d bytes" % (a.out, os.path.getsize(a.out))); sys.exit(0)
    base = 0x14000000 if module else 0x18000000
    if LINUX: linux_link(rsp, base)
    elf = os.path.join(B, "app.dll")
    # the linker's own layout, but with what is constant before what is not, as on the CMM2, and the CMM2's names for its ends: a program may ask
    # whether an address is "ROM"
    lds = q(P + "gcc", "-shared", "-nostdlib", "-Wl,--verbose").split("=" * 50)[1].lstrip("=\n"); i = lds.index("  .rdata BLOCK("); k = lds.index("\n  }\n", i) + 5; ro = lds[i:k]
    lds = lds[:i] + lds[k:]; i = lds.index("  .data BLOCK("); lds = lds[:i] + ro + "  __image_start = __image_base__;\n  __fini_array_end = .;\n" + lds[i:]
    open(os.path.join(B, "layout.ld"), "w").write(lds)
    r = subprocess.run([P + ("g++" if cxx else "gcc"), "-m64", "-shared", "-nostdlib", "-static", "-o", elf, "@" + rsp, "-T", os.path.join(B, "layout.ld"), "-Wl,--entry=cmm2_dllmain,--image-base,%#x,--disable-dynamicbase,--disable-high-entropy-va,--gc-sections,-Map=%s" % (base, os.path.join(B, "map.txt"))]
        + [f for f in a.ldflag if "wrap" in f] + ["-Wl," + x for x in DEFS] + ["-Wl,--start-group"] + (["-lstdc++"] if cxx else []) + LIBS + ["-Wl,--end-group"], capture_output=True, text=True, errors="replace")
    if r.returncode:
        und = sorted(set(re.findall(r"undefined reference to [`'](\S+?)'", r.stderr)))
        print("undefined: " + " ".join(und) if und else r.stderr[:3000]); sys.exit(1)
    subprocess.run([P + "strip", "--strip-debug", "-o", a.out, elf], check=True)
    d = bytearray(open(a.out, "rb").read())
    pe = int.from_bytes(d[60:64], "little"); at = pe + 24 + int.from_bytes(d[pe + 20:pe + 22], "little")
    for i in range(int.from_bytes(d[pe + 6:pe + 8], "little")):              # its constants may be written, as on the CMM2, where all of a program is in RAM
        if d[at + i * 40:at + i * 40 + 8].rstrip(b"\0") == b".rdata": d[at + i * 40 + 39] |= 0x80
    k = int.from_bytes(d[60:64], "little") + 88; d[k:k + 4] = bytes(4)       # the header's checksum: the file's CRC-32, that word as 0, which the loader checks (win/app.c)
    d[k:k + 4] = zlib.crc32(d).to_bytes(4, "little"); open(a.out, "wb").write(d); print("%s: %d bytes" % (a.out, os.path.getsize(a.out)))
    finish()
def finish():
    own = os.environ.get("MMB4W_OWN", "").split(",")        # (tools/apps.py --own: the same again as a part of the exe)
    if os.path.basename(a.out) in own:
        n = os.path.splitext(os.path.basename(a.out))[0]; os.makedirs(HOME + "/own", exist_ok=True)
        sys.exit(subprocess.run([sys.executable, os.path.abspath(__file__), HOME + "/own/%s.o" % n] + sys.argv[2:] + ["--builtin", n], env=dict(os.environ, MMB4W_OWN="")).returncode)

def linux_link(rsp, base):
    """An ELF program for a fixed place, its head at the entry address, its C library's routines named as any program's are: lin/os.c puts them in"""
    elf = os.path.join(B, "app.elf"); s = subprocess.run(["ld", "-z", "separate-code", "-z", "max-page-size=0x4000", "--verbose"], capture_output=True, text=True, check=True).stdout.split("=" * 50)[1]
    for old, new in (("  .data           :\n  {\n", "  .data           :\n  {\n    __data_start__ = .;\n"), ("  _edata = .;", "  __data_end__ = .; _edata = .;"), ("  __bss_start = .;", "  __bss_start = .; __bss_start__ = .;"), ("  _end = .;", "  __bss_end__ = .; _end = .;"), ("  .eh_frame_hdr   : { *(", "  .eh_frame_hdr   : { __eh_frame_hdr_start = .; *(")):
        if s.count(old) != 1: sys.exit("ld's script is not as this knows it: " + old)
        s = s.replace(old, new)
    open(os.path.join(B, "layout.ld"), "w").write(s)
    r = subprocess.run(["gcc", "-no-pie", "-nostdlib", "-o", elf, "@" + rsp, "-T", os.path.join(B, "layout.ld"), "-Wl,--entry=cmm2_app,-Ttext-segment=%#x,-z,now,-z,norelro,-z,noexecstack,-z,separate-code,-z,max-page-size=0x4000,%s-eh-frame-hdr,--build-id=none,--gc-sections,--defsym=__image_start=__executable_start,-Map=%s" % (base, "-" if cxx else "--no", os.path.join(B, "map.txt"))]
        + [f for f in a.ldflag if "wrap" in f] + (["-Wl,--start-group,-Bstatic", "-lstdc++", "-lgcc", "-lgcc_eh", "-Wl,--end-group,-Bdynamic"] if cxx else ["-Wl,-Bstatic", "-lgcc", "-Wl,-Bdynamic"]) + ["-Wl,--as-needed", os.path.join(B, "host.so"), "-lm", "-lc"] + (["-Wl,-Bstatic", "-lgcc"] if ARM64 else []), capture_output=True, text=True, errors="replace")
    if r.returncode:
        und = sorted(set(re.findall(r"undefined reference to [`'](\S+?)'", r.stderr)))
        print("undefined: " + " ".join(und) if und else r.stderr[:3000]); sys.exit(1)
    if " TLS " in q("readelf", "-lW", elf): sys.exit("it has variables of a thread's own (TLS), which cannot be loaded")
    subprocess.run(["strip", "--strip-debug", "-o", a.out, elf], check=True)
    d = bytearray(open(a.out, "rb").read()); d[48:52] = bytes(4)            # the header's flags, which nothing uses here: the file's CRC-32, that word as 0 (win/app.c)
    d[48:52] = zlib.crc32(d).to_bytes(4, "little"); open(a.out, "wb").write(d); print("%s: %d bytes" % (a.out, os.path.getsize(a.out)))
    finish(); sys.exit(0)

def gcc(argv):
    """gcc.py's: one file compiled as job() does, for a make.py that calls the compiler itself; anything else is the compiler's"""
    src = [w for w in argv if re.search(r"\.(c|cpp|cc|cxx)$", w, re.I) and not w.startswith("-")]
    if "-E" in argv and "-nostdinc" not in argv: argv = argv + ISYS(any(isx(s) for s in src))
    if "-c" not in argv or len(src) != 1 or "-o" not in argv: return subprocess.run([P + "gcc"] + argv).returncode
    k = argv.index("-o"); o = argv[k + 1]; rest = argv[:k] + argv[k + 2:]; rest.remove(src[0])
    if "-nostdinc" not in rest: rest += ISYS(isx(src[0]))
    rc, err = compiled([P + ("g++" if isx(src[0]) else "gcc")] + rest + [src[0], "-o", o], src[0], o); sys.stderr.write(err); return rc
if not LIB: main()
