#!/usr/bin/env python3
"""keep.py: what MMBasic keeps when it is closed: options, VAR SAVE's variables (the CMM2's battery keeps those), a program in the flash. A second MMBasic that runs at the
same time has a copy, and what it saves is not kept. RC1 lost VAR SAVE's variables."""
import os, re, shutil, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con
EXE = os.path.join(HERE, "..", "MMBasic.exe" if os.name == "nt" else "mmbasic"); H = tempfile.mkdtemp(prefix="mmb4w-keep"); bad = 0
class Run:
    def __init__(s, port): s.c = Con(port=port, exe=EXE, home=H, args=["-mute", "-local"]); s.first = s.c.read(4)
    def do(s, t): s.c.send(t + "\r"); return re.sub(r"\x1b\[[0-9;?]*[A-Za-z]", "", s.c.read(3)).replace("\r", "").split("\n", 1)[-1].rsplit(">", 1)[0].strip()
    def end(s): s.c.send("QUIT\r"); time.sleep(1)
def say(what, ok, got): global bad; bad += not ok; print("%-62s %s" % (what, "ok" if ok else "WRONG: %r" % (got,)))
r = Run(2760); o = r.do("VAR RESTORE"); say("VAR RESTORE with nothing saved yet", o == "", o)
for t in ("OPTION TAB 4", "DIM INTEGER n = 4711", 'DIM STRING t = "kept words"', "DIM FLOAT a(3) = (1.5, 2.5, 3.5, 4.5)", "VAR SAVE n, t, a()"): o = r.do(t); o and say(t, False, o)
r.end(); r = Run(2761); r.do("DIM FLOAT a(3)"); e = r.do("VAR RESTORE"); o = r.do("PRINT n; t; a(0); a(3)"); say("closed and started: an integer, a string and an array", "4711kept words 1.5 4.5" in o and not e, (e, o))
o = r.do("OPTION LIST"); say("an option", "OPTION TAB 4" in o, o)
q = Run(2762); e = q.do("DIM FLOAT a(3)"); q.do("VAR RESTORE"); o = q.do("PRINT n"); say("a second one at the same time has them too", o == "4711", o); q.do("n = 5"); q.do("VAR SAVE n"); q.do("VAR RESTORE"); o = q.do("PRINT n"); say("and its own, as long as it runs", o == "5", o); q.end()
r.do("n = 42"); r.do("VAR SAVE n"); r.end(); r = Run(2763); r.do("DIM FLOAT a(3)"); r.do("VAR RESTORE"); o = r.do("PRINT n; t"); say("the first one's are those that are kept", "42kept words" in o, o)
r.do("VAR CLEAR"); r.end(); r = Run(2764); e = r.do("VAR RESTORE"); o = r.do("PRINT n"); say("VAR CLEAR", e == "" and "4" not in o, (e, o)); o = r.do("FILES"); say("FILES does not show them", ".mmbasic" not in o, o); r.end()
shutil.rmtree(H, ignore_errors=True); print("%d wrong" % bad); sys.exit(bad > 0)
