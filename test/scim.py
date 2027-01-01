#!/usr/bin/env python3
"""scim.py [-exe MMBasic] [-app scim.app]: the spreadsheet: typed at, saved, left by :q, :q! and :wq, and started again. It once stopped for ever as it was left (it writes
its history with fwprintf). Its text is UTF-8, as on a CMM2. Muted, on a console port. About 20 s."""
import os, re, shutil, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
import glob
from conport import Con; from job import EXENAME
a = sys.argv[1:]; opt = dict(zip(a[::2], a[1::2])); EXE = opt.get("-exe", os.path.join(HERE, "..", EXENAME))
APP = opt.get("-app") or (os.path.join(HERE, "..", "apps", "scim", "scim.app") if os.name == "nt" else glob.glob(os.path.join(HERE, "..", "apps-linux", os.uname().machine, "scim", "scim.app"))[0])
HOME = tempfile.mkdtemp(prefix="mmb4w-scim"); S = os.path.join(HOME, "scim"); os.makedirs(S); shutil.copy(APP, S); bad = 0
def check(n, ok, what=""):
    global bad; bad += not ok; print("%-62s %s" % (n, "ok" if ok else "WRONG " + repr(what)[-400:]), flush=True)
def data(n): f = os.path.join(S, n); return open(f, "rb").read() if os.path.exists(f) else b"(none)"
plain = lambda o: re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]|\x1b[()][0-9A-B]|\x1b[=>78]", "", o)
c = Con(port=2499, exe=EXE, home=HOME, args=["-mute", "-local"]); c.read(4)
def session(args, *keys):                        # started, typed at, and then: is MMBasic there again
    c.send('RUN "A:/scim/scim.app"%s\r' % (args and ", " + args)); c.read(1.5, None)
    for k in keys: c.s.sendall(k); c.read(.35, None)
    c.read(1, None); c.send("Print 6 * 7\r"); o = plain(c.read(2)); return bool(re.search(r"\n\s*42\r", o)), o
ok, o = session("", b"=12\r", b"\x1b" * 0 + b":q!\r"); check("left by :q!", ok, o)
if not ok: c.close(); print("1 wrong: nothing more can be tried"); sys.exit(1)
ok, o = session("", b"=34\r", b"j", b"<caf\xe9 \xf15\r", b":w A:/scim/one.sc\r", b":q\r"); check("saved with an accent, and left by :q", ok, o)
d = data("one.sc"); check("the sheet is in UTF-8", "café ñ5".encode() in d and b"= 34" in d, d[-300:])
ok, o = session("A:/scim/one.sc", b"j", b"j", b"=A0*2\r", b":wq\r"); check("opened again, and left by :wq", ok, o)
e = data("one.sc"); check("its text is as it was, and the sum is there", "café ñ5".encode() in e and re.search(rb"let A\d = .*A0\*2", e), e[-300:])
h = data("sc-iminfo"); check("the history is written, a command a line", b":w A:/scim/one.sc\n" in h.replace(b"\r", b"") or b"w A:/scim/one.sc" in h, h[:300])
open(os.path.join(S, "old.sc"), "wb").write(d.replace("café ñ5".encode(), b"caf\xe9 \xf15")); ok, o = session("A:/scim/old.sc", b":w! A:/scim/new.sc\r", b":q!\r")
check("a sheet with the old single-byte accents still opens", ok and (b"caf\xe9 \xf15" in data("new.sc") or "café ñ5".encode() in data("new.sc")), data("new.sc")[-200:])
c.send("QUIT\r"); time.sleep(.3); c.close(); shutil.rmtree(HOME, ignore_errors=True); print("%d wrong" % bad); sys.exit(1 if bad else 0)
