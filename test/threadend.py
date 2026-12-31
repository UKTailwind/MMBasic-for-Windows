#!/usr/bin/env python3
"""threadend.py [exe]: the last thread ends while the main program is in each kind of wait (FAULTS.md 3). Muted. About 8 s."""
import os, re, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from conport import Con; from job import EXENAME, WSL, wsl, drive
EXE = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", EXENAME); HOME = tempfile.mkdtemp(prefix="mmb4w-tend"); bad = 0
WAITS = [("PAUSE", "Pause 20"), ("THREAD WAIT", "Thread Wait 1"), ("PAGE COPY ,B", "Page Copy 0 To 0,B"), ("FRAMEBUFFER WAIT", "Framebuffer Wait"),
         ("SYNC", "Sync 30,M : Sync"), ("INPUT", 'Input "?",a$')]
for k, (name, wait) in enumerate(WAITS):
    n = 1 if name == "INPUT" else 10
    with open(os.path.join(HOME, "t.bas"), "w", newline="\r\n") as f:
        f.write('Option Explicit\nOption Default None\nDim Integer i, ended\nDim String a$\nFor i = 1 To %d\nThread Start 1, one\n%s\nDo While ended < i : Loop\nNext\n'
                'Thread Start 1, one\nThread Wait 1\nPrint "waits done";ended\nEnd\nSub one\nPause %d\nInc ended\nEnd Sub\n' % (n, "\n".join(wait.split(" : ")), 200 if name == "INPUT" else 3))
    c = Con(port=2480 + k, exe=EXE, home=HOME, args=["-mute", "-local"]); c.read(4); c.send('RUN "t.bas"\r')
    if name == "INPUT": time.sleep(.7); c.send("x\r")
    o = re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", c.read(5)); ok = "waits done %d" % (n + 1) in o and "crash" not in o; bad += not ok
    print("%-18s %s" % (name, "ok" if ok else "WRONG " + " | ".join(o.split("\n"))[-160:].replace("\r", ""))); c.close()
print(bad, "wrong"); sys.exit(bad > 0)
