#!/usr/bin/env python3
"""tabs.py [console|telnet]: a tab on the console, on LPT1: and to a telnet client is the spaces up to OPTION TAB's next column (the CMM2's 1ff3c30, 6db5846); in a
file it is a tab. LPT1:'s jobs are written to files by printer.app's -o: nothing is printed. telnet: MMBasic with its window (hidden), for what the screen counts too;
on Linux by xs.sh. About 15 s each."""
import os, re, socket, subprocess, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); sys.path.insert(0, os.path.join(HERE, "..", "tools")); sys.dont_write_bytecode = True
from job import EXENAME
HOME = tempfile.mkdtemp(prefix="mmb4w-tabs"); bad = 0
def put(n, t): open(os.path.join(HOME, n), "wb").write(t.replace("\n", "\r\n").encode("latin-1"))
def check(n, ok, what=""):
    global bad; bad += not ok; print("%-66s %s" % (n, "ok" if ok else "WRONG " + repr(what)[-300:]), flush=True)
plain = lambda o: re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", o)
def spread(s, n):                                # its tabs as spaces to every nth column
    o = ""
    for c in s: o += " " * (n - len(o) % n) if c == "\t" else c
    return o
PROG = '''Print "ab", "c"
Print "abcdefghij", "k", "l"
Print 1, Tab(20); "x"
Print "abc", : a = Pos : Print "!" : Print "pos"; a
Print "a" + Chr$(9) + "b"
Open "t.txt" For Output As #2 : Print #2, "ab", "c" : Close #2
Print "end"
'''
def lines(o): return [l.rstrip("\r") for l in plain(o).split("\n")]
def judge(what, o, n):
    L = lines(o); at = next((i for i, l in enumerate(L) if l.startswith("ab ") or l == "abc" or l.startswith("ab\t")), None)
    if at is None: return check(what, False, o)
    g = L[at:at + 7]; w = [spread("ab\tc", n), spread("abcdefghij\tk\tl", n), " 1" + " " * 17 + "x", spread("abc\t!", n), "pos %d" % (len(spread("abc\t", n)) + 1), spread("a\tb", n), "end"]
    check(what, g == w, [(x, y) for x, y in zip(g, w) if x != y] or o)
def console():
    from conport import Con
    c = Con(port=2497, exe=os.path.join(ROOT, EXENAME), home=HOME, args=["-mute", "-local"]); c.read(4); say = lambda t, s=6: c.cmd(t, s); put("t.bas", PROG)
    def job(t):                                  # (byte 53 of a job is the second at which it was made)
        f = os.path.join(HOME, "x.prn"); os.path.exists(f) and os.remove(f); put("j.bas", 'Open "LPT1:-o A:/x.prn -t T" For Output As #1\n%s\nClose #1\n' % t); o = say('RUN "j.bas"', 20)
        if not os.path.exists(f): return o
        b = open(f, "rb").read(); return b[:53] + b[54:]
    def same(a, b):
        for k in range(3):                       # (the heading has the time in it: again, if the minute changed)
            x, y = job(a), job(b)
            if isinstance(x, bytes) and x == y: return True
        return False
    for n in (2, 3, 4, 8, 10):
        o = say("OPTION TAB %d" % n); check("OPTION TAB %d" % n, "rror" not in o and "nvalid" not in o, o); judge("   the console, in a program", say('RUN "t.bas"'), n)
        o = lines(say('Print "ab", "c"')); check("   and at the prompt", spread("ab\tc", n) in o, o)
        t = open(os.path.join(HOME, "t.txt"), "rb").read(); check("   a file still has the tab itself", t == b"ab\tc\r\n", t)
        s = lambda col: n - col % n
        check("   LPT1:", same('Print #1, "ab", "c"\nPrint #1, "abcdefghij", "k"', 'Print #1, "ab" + Space$(%d) + "c"\nPrint #1, "abcdefghij" + Space$(%d) + "k"' % (s(2), s(10))))
        if n in (4, 10):
            l1, u2, u4 = "Chr$(233) + Chr$(160)", "Chr$(195) + Chr$(169)", "Chr$(240) + Chr$(159) + Chr$(152) + Chr$(128)"
            for name, x, k in (("two Latin-1 letters", l1, 2), ("UTF-8 of two bytes", u2, 1), ("UTF-8 of four", u4, 1)): check("   LPT1: after " + name, same('Print #1, %s, "k"' % x, 'Print #1, %s + Space$(%d) + "k"' % (x, s(k))))
            check("   LPT1: UTF-8 split between two PRINTs", same('Print #1, Chr$(195); : Print #1, Chr$(169), "k"', 'Print #1, %s + Space$(%d) + "k"' % (u2, s(1))))
            check("   (and a job with a space more is another job)", job('Print #1, "ab", "c"') != job('Print #1, "ab" + Space$(%d) + "c"' % (s(2) + 1)))
            c.send('Print "\tq"\r'); o = lines(c.read(4)); check("   the Tab key", " " * s(len("> Print \"") - 2) + "q" in o, o)
    say("CPU RESTART", 5); o = say("OPTION LIST"); check("10 is still there after a restart", "10" in " ".join(l for l in lines(o) if "TAB" in l.upper()), o)
    o = say("OPTION TAB 5"); check("OPTION TAB 5 is refused", "rror" in o or "nvalid" in o or "nrecognised" in o, o)
    c.send("QUIT\r"); time.sleep(.3); c.close()
def telnet():
    import shot
    A = ["-local", "-flash", HOME + "/flash.bin"]
    def start(k): r = shot.Run(exe=os.path.join(ROOT, EXENAME), home=HOME, port=2975 + k, args=A); time.sleep(1.2); r.read(.5); return r
    put("t.bas", PROG); r = start(0); r.send("OPTION TELNET CONSOLE ON"); r.read(1.5); r.close(); time.sleep(.5); r = start(1); port = 23
    if os.name == "nt":
        p = [l.split()[1] for l in subprocess.run(["netstat", "-ano", "-p", "tcp"], capture_output=True, text=True).stdout.split("\n") if l.strip().endswith(" %d" % r.p.pid) and "LISTEN" in l]
        p = [int(x.split(":")[1]) for x in p if not x.endswith(":2976")]; port = next((x for x in p if x in (23, 2323)), p[0] if p else 23)
    s = socket.create_connection(("127.0.0.1", port), 3); s.settimeout(.4)
    def rd():
        d = b""
        try:
            while True:
                x = s.recv(4000)
                if not x: break
                d += x
        except OSError: pass
        return re.sub(rb"\xff[\xfb-\xfe].", b"", d).replace(b"\r\0", b"\r").decode("latin-1")     # (telnet has a 0 after a CR alone)
    rd()
    for n in (2, 3, 8, 10):
        r.send("OPTION TAB %d" % n); r.read(.5); rd(); r.send('RUN "t.bas"'); o = r.read(1); judge("OPTION TAB %d: with the window, the console port" % n, o, n); judge("   the telnet client", rd(), n)
    s.close(); r.close()
for p in sys.argv[1:] or ["console"]: {"console": console, "telnet": telnet}[p]()
print("%d wrong" % bad); sys.exit(1 if bad else 0)
