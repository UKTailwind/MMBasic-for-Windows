#!/usr/bin/env python3
"""telnet2.py: two telnet clients; the older one's connection is reset, and the newer one must still have the console. About 8 s.
Wrong until the CMM2's source has the PicoMite's correction (FAULTS.md, "Waiting for the CMM2")."""
import sys,os,time,re,socket,struct
T=os.path.join(os.environ["TEMP"],"mmb4w"); ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0,ROOT+"/tools"); sys.dont_write_bytecode=True
import shot; from job import EXENAME
H=T+"/tel2"; os.makedirs(H,exist_ok=True); P=2323
A=["-local","-flash",H+"/flash.bin"]
def start(k):
    r=shot.Run(exe=ROOT+"/"+EXENAME,home=H,port=2985+k,args=A); time.sleep(1.2); print(repr(r.read(.5)[-60:])); return r
r=start(0); r.send("OPTION TELNET CONSOLE ON"); print(repr(r.read(1.5)[-120:])); r.close(); time.sleep(.5); r=start(1)
import subprocess
o="" if os.name!="nt" else subprocess.run(["netstat","-ano","-p","tcp"],capture_output=True,text=True).stdout; ports=[l.split()[1] for l in o.split("\n") if l.strip().endswith(" %d"%r.p.pid) and "LISTEN" in l]; print("listening",ports)
port=[int(p.split(":")[1]) for p in ports if not p.endswith(":2986")]; port=[p for p in port if p in (23,2323)] or port or [23]
def con(): s=socket.create_connection(("127.0.0.1",port[0]),3); s.settimeout(1.0); return s
def rd(s):
    d=b""
    try:
        while True:
            x=s.recv(2000)
            if not x: return d,"closed"
            d+=x
    except socket.timeout: return d,"open"
    except OSError as e: return d,"reset"
a=con(); rd(a); b=con(); time.sleep(.3); rd(b)
r.send('PRINT "one"'); time.sleep(.3); print("older",rd(a)); print("newer",rd(b))
a.setsockopt(socket.SOL_SOCKET,socket.SO_LINGER,struct.pack("hh" if os.name=="nt" else "ii",1,0)); a.close(); time.sleep(.5)
r.send('PRINT "two"'); time.sleep(.3); x=rd(b); print("newer, after the older's reset",x); bad=int(b"two" not in x[0] or r.p.poll() is not None); r.close(); print(bad,"wrong"); sys.exit(bad)
