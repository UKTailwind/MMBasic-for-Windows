#!/usr/bin/env python3
"""lpt.py: what heads the pages of LPT1: (the CMM2's cfdfadc). Each job is written to a file by printer.app's -o: nothing is printed, and no printer is asked.
A page is a picture, so a heading is looked at by comparing the job with one whose heading is given by -t. About 10 s."""
import os, re, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME
HOME = tempfile.mkdtemp(prefix="mmb4w-lpt"); bad = 0
def put(n, t): open(os.path.join(HOME, n), "w", newline="\r\n").write(t)
def check(n, ok, what=""):
    global bad; bad += not ok; print("%-58s %s" % (n, "ok" if ok else "WRONG " + str(what)[-400:]), flush=True)
c = Con(port=2498, exe=os.path.join(HERE, "..", EXENAME), home=HOME, args=["-mute", "-local"]); c.read(4)
def say(t): c.send(t + "\r"); return re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", c.read(20))
os.makedirs(os.path.join(HOME, "sub"), exist_ok=True)
put("other.bas", "Print 1\nPrint 2\n"); put("sub/third.bas", "Print 3\n")
def made(o):                                     # the job, or what was said instead (byte 53 is the second at which it was made)
    f = os.path.join(HOME, "x.prn")
    if not os.path.exists(f): return o
    b = open(f, "rb").read(); return b[:53] + b[54:]
JOBS = {  # name: (what is listed or printed, its heading)
    "a file by its name": ('List All #1, "other.bas"', "other.bas"), "a file in a folder": ('List All #1, "sub/third.bas"', "third.bas"),
    "two files, the first": ('List All #1, "other.bas" : List All #1, "sub/third.bas"', "other.bas"), "the program itself": ("List All #1", "job.bas"),
    "no listing: the program's name": ('Print #1, "hello"', "job.bas")}
def job(cmd, opt=""):
    f = os.path.join(HOME, "x.prn"); os.path.exists(f) and os.remove(f)
    put("job.bas", 'Open "LPT1:-o A:/x.prn " + MM.CmdLine$ For Output As #1\n%s\nClose #1\n' % cmd); o = say('RUN "job.bas"' + (opt and ", " + opt))
    return made(o)
def minute(f):                                   # (the heading has MMBasic's time in it: again, if its minute changed meanwhile)
    now = lambda: re.search(r"\d\d:\d\d", say("Print Time$").split("\n", 1)[-1])[0]
    while True:
        t = now(); v = f()
        if now() == t: return v
for n, (cmd, head) in JOBS.items():
    a, b, w = minute(lambda: (job(cmd), job(cmd, "-t " + head), job(cmd, "-t Wrong")))
    check(n, isinstance(a, bytes) and a == b, a if isinstance(a, str) else "another heading"); check("   and -t still wins", a != w and isinstance(w, bytes), w)
put("job.bas", "Print 1\n"); say('NEW'); f = os.path.join(HOME, "x.prn")
def prompt(opt): os.path.exists(f) and os.remove(f); o = say('Open "LPT1:-o A:/x.prn%s" For Output As #1' % opt) + say('List All #1, "other.bas"') + say("Close #1"); return made(o)
a, b = minute(lambda: (prompt(""), prompt(" -t other.bas"))); check("the same at the prompt", isinstance(a, bytes) and a == b, a if isinstance(a, str) else "another heading")
c.send("QUIT\r"); time.sleep(.3); c.close(); print("%d wrong" % bad); sys.exit(1 if bad else 0)
