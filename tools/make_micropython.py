#!/usr/bin/env python3
"""make_micropython.py: MicroPython for MMBasic for Windows, from its CMM2 port as it stands (github.com/UKTailwind/micropython, branch cmm2, ports/cmm2).
tools/apps.py puts it beside a copy of that tree as make.py. The port's own Makefile makes the objects, with this SDK's compiler; build.py links them.
A PC's processor needs MicroPython's own general ways to unwind (setjmp) and to find the registers; its Thumb code makers are off (app_patches.py)."""
import glob, os, re, shlex, shutil, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); SDK = os.path.abspath(os.path.join(HERE, "..", "..", "tools", "sdk")); PORT = os.path.join(HERE, "ports", "cmm2")
sys.path.insert(0, SDK); sys.dont_write_bytecode = True; import build
flags = [f for f in build.CFLAGS if not f.startswith(("-std=", "-W", "-O", "-g"))]
env = dict(os.environ, CFLAGS_EXTRA="-w -DMICROPY_NLR_SETJMP=1 -DMICROPY_GCREGS_SETJMP=1 -DMPZ_DIG_SIZE=16 -D_NEWLIB_VERSION='\"4.4.0\"'", PYTHONDONTWRITEBYTECODE="1")
key = "\n".join(flags) + env["CFLAGS_EXTRA"] + "".join(str(os.path.getmtime(f)) for d in ("", "include", "include/sys") for f in sorted(glob.glob(os.path.join(SDK, d, "*.*")))); kf = os.path.join(PORT, "win.key")
if not os.path.exists(kf) or open(kf).read() != key: shutil.rmtree(os.path.join(PORT, "build-win"), ignore_errors=True); open(kf, "w").write(key)          # (make does not know of the flags or the SDK)
open(os.path.join(PORT, "win.mk"), "w").write(".PHONY: win.rsp\nwin.rsp: $(OBJ)\n\t$(file >$@,$(OBJ))\n")
r = subprocess.run(["make", "-j%d" % os.cpu_count(), "CROSS_COMPILE=" + build.P, "CC=%s %s" % (sys.executable, build.GCC), "CMM2_SDK=" + SDK, "CFLAGS_MCU=" + " ".join(shlex.quote(f) for f in flags),
                    "BUILD=build-win", "SRC_S=", "SDK_O=", "-f", "Makefile", "-f", "win.mk", "win.rsp"] + sys.argv[1:], cwd=PORT, env=env)
if r.returncode: sys.exit(r.returncode)
m = open(os.path.join(PORT, "Makefile")).read(); arg = lambda n: re.search(r"mkimage\.py.*--%s (\d+)" % n, m)[1]
os.makedirs(os.path.join(HERE, "out"), exist_ok=True); objs = [os.path.join(PORT, o) for o in open(os.path.join(PORT, "win.rsp")).read().split()]
sys.exit(subprocess.run([sys.executable, os.path.join(SDK, "build.py"), os.path.join(HERE, "out", "micropython.app"), "--api", arg("api"), "--stack", arg("stack"), "--heap", arg("heap")] + objs).returncode)
