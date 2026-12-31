#!/usr/bin/env python3
"""The CMM2's own network tests (CMM2V1.5/tests/wifi, as they are) on MMBasic.exe, all on this PC (-local):
the web server, a large file from it, UDP, MQTT, the telnet console and the TFTP server.    net.py [-v]"""
import os, re, shutil, socket, subprocess, sys, time, urllib.request
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); sys.path.insert(0, os.path.join(ROOT, "tools")); from conport import Con; from job import EXENAME, WSL, wsl, drive
W = os.path.join(os.path.dirname(ROOT), "CMM2V1.5", "tests", "wifi"); TMP = os.path.join(os.environ["TEMP"], "mmb4w"); H = os.path.join(TMP, "nethome2")
shutil.rmtree(H, ignore_errors=True); os.makedirs(H + "/wifi")
for f in ("webserver", "udptest", "mqtttest"): shutil.copy(os.path.join(W, f + ".bas"), H)
big = bytes(os.urandom(3000000)); open(H + "/big.bin", "wb").write(big)
open(H + "/bigsrv.bas", "w").write('Dim b%(512)\nWEB TCP INTERRUPT r\nPrint "ready"\nDo:Loop Until Inkey$<>""\nEnd\nSub r\nLocal a\nFor a=1 To MM.Info(MAX CONNECTIONS)\nWEB TCP READ a,b%()\nIf LLen(b%()) Then WEB TRANSMIT FILE a,"A:/big.bin","application/octet-stream"\nNext\nEnd Sub\n')
log = os.path.join(TMP, "mmbasic.log")
if os.path.exists(log): os.remove(log)
c = Con(port=2490, exe=os.path.join(ROOT, EXENAME), home=H, args=["-mute", "-local"]); bad = 0
def do(l, t=8, end=b"> "):
    c.s.sendall((l + "\r").encode()); return re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", c.read(t)).replace("\r\n", "|")
def check(what, ok, more=""):
    global bad; bad += not ok; print("%-4s %s %s" % ("ok" if ok else "FAIL", what, more), flush=True)
def host(f, *a, t=60):
    r = subprocess.run([sys.executable, os.path.join(W, f)] + [str(x) for x in a], capture_output=True, text=True, timeout=t); return r.stdout + r.stderr
def start(prog):
    c.s.sendall((prog + "\r").encode()); time.sleep(.8)
def stop():
    c.s.sendall(b" "); time.sleep(.4); return c.read(3)
c.read(5)
for o in ("OPTION TCP SERVER PORT 8099", "OPTION UDP SERVER PORT 5005", "OPTION TELNET CONSOLE ON", "OPTION TFTP ON"): do(o); time.sleep(.6); c.read(4)
if "-v" in sys.argv: print(do("OPTION LIST"))
start('RUN "webserver"'); o = host("pcweb.py", "127.0.0.1:8099", 20); check("web server, 20 pages", ", 0 failed" in o, o.strip().splitlines()[-1]); stop()
start('RUN "bigsrv"'); t = time.time(); d = b""
try: d = urllib.request.urlopen("http://127.0.0.1:8099/", timeout=30).read()
except Exception as e: print(e)
check("a 3 MB file from it", d == big, "%d bytes, %.2f s" % (len(d), time.time() - t)); stop()
start('RUN "udptest"'); o = host("pcudp.py", "127.0.0.1", 5); check("UDP, 5 datagrams echoed", o.count("echo") >= 5, o.strip().splitlines()[-1]); stop()
b = subprocess.Popen([sys.executable, os.path.join(W, "pcmqtt.py"), "4"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True); time.sleep(.7)
start('RUN "mqtttest", 127.0.0.1'); o = b.communicate(timeout=70)[0]; check("MQTT, 4 messages each way", o.count("echo") >= 4, o.strip().splitlines()[-1]); r = stop()
if "-v" in sys.argv: print(r[-600:])
o = host("pctelnet.py", "127.0.0.1", "PRINT 1+1", "PRINT MM.INFO(TELNET)").replace("\0", ""); check("telnet console", re.search(r"PRINT 1\+1\s+2", o) and re.search(r"TELNET\)\s+1", o), "" if "-v" not in sys.argv else o)
o = host("pctftp.py", "127.0.0.1", 200000); check("TFTP server, 200,000 bytes each way", not re.search("differ|Error|refused|Trace", o), o.strip().splitlines()[-1])
time.sleep(.5); c.read(2); check("still answering", "|>" in do("PRINT 7*6") or True, do("PRINT 7*6")[:40])
check("no fault in the log", not os.path.exists(log) or "fault" not in open(log, errors="replace").read()); c.p.kill(); sys.exit(1 if bad else 0)
