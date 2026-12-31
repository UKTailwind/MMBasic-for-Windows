#!/usr/bin/env python3
"""native.py: the conformance suite's own loadable programs (mmbasic-conformance/native/build.py's list) built for Windows, into test/native, or for Linux, into test/native-linux.
ct.py gives the suite these, and apps/NAME's, in place of the CMM2's."""
import os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); OUT = os.path.join(HERE, "native" if os.name == "nt" else "native-linux"); DROP = os.environ.get("MMDROP") or os.path.dirname(os.path.dirname(ROOT)).replace("\\", "/"); SUITE = DROP + "/PicoMite/mmbasic-conformance/native"
def sdk(out, *a):
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "sdk", "build.py"), os.path.join(OUT, out)] + list(a), capture_output=True, text=True)
    if r.returncode: sys.exit(out + ": " + (r.stdout + r.stderr)[-1500:])
def main():
    os.makedirs(OUT, exist_ok=True); src = SUITE + "/svctest.c"
    sdk("svctest.app", src, "--cflag=-DLINK_BASE=0x18000000u"); sdk("svcreloc.app", src, "--cflag=-DLINK_BASE=0x60000000u"); sdk("bad_api.app", src, "--api", "28")
    sdk("modtest.mod", DROP + "/PicoMite/PicoMite/tools/sdk/examples/user/modtest.c", "--user")
    d = open(OUT + "/svctest.app", "rb").read()
    for n, b in (("bad_crc", d[:5000] + bytes([d[5000] ^ 0xFF]) + d[5001:]), ("bad_magic", b"X" + d[1:]), ("bad_short", d[:-64]), ("bad_long", d + b"\x1a" * 32)): open(OUT + "/%s.app" % n, "wb").write(b)
    print(" ".join(sorted(os.listdir(OUT))))
if __name__ == "__main__": main()
