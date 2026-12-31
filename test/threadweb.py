#!/usr/bin/env python3
"""threadweb.py [exe]: the last thread ends during the main program's WEB command; the next thread's WEB command must not wait for ever
(the CMM2's e50d7f7). Its server is its own, on this PC. About 5 s."""
import sys,os,time,re,socket,threading
T=os.path.join(os.environ["TEMP"],"mmb4w"); ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0,ROOT+"/tools"); sys.dont_write_bytecode=True
import shot; from job import EXENAME
s=socket.socket(); s.bind(("127.0.0.1",2788)); s.listen(5)
def one(c):
    try:
        while True:
            d=c.recv(500)
            if not d: break
            time.sleep(.6); c.send(b"answer")
    except OSError: pass
def srv():
    while True: threading.Thread(target=one,args=(s.accept()[0],),daemon=True).start()
threading.Thread(target=srv,daemon=True).start()
H=T+"/web1"; os.makedirs(H,exist_ok=True)
open(H+"/w.bas","w").write('''Dim integer b(100), c(100), d, t
Web Open Tcp Client "127.0.0.1", 2788
Thread Start 1, short
t = Timer : Web Tcp Client Request "one", b(), 4000
Print "main "; LGetStr$(b(),1,LLen(b())); " after 600 ms "; Timer - t >= 550
Thread Start 2, asks
t = Timer
Do While d = 0 And Timer - t < 5000 : Pause 20 : Loop
Print "thread done "; d
Web Close Tcp Client
End
Sub short
Pause 100
End Sub
Sub asks
Web Tcp Client Request "two", c(), 4000
Print "thread "; LGetStr$(c(),1,LLen(c()))
d = 1
End Sub
''')
exe=sys.argv[1] if len(sys.argv)>1 else ROOT+"/"+EXENAME
r=shot.Run(exe=exe,home=H,port=int(sys.argv[2]) if len(sys.argv)>2 else 2787,args=["-local"]); time.sleep(.8); r.read(.2); r.send('RUN "w.bas"'); o=""; e=time.time()+14; time.sleep(.3)
while time.time()<e and not re.search(r"\n> ?$",re.sub(r"\x1b\[[0-9;?]*[A-Za-z]","",o)): o+=r.read(.3)
o=re.sub(r"\x1b\[[0-9;?]*[A-Za-z]","",o).replace("\r","").strip(); print(o); r.close(); bad=[x for x in ("main answer after 600 ms  1","thread answer","thread done  1") if x not in o]; print(len(bad),"wrong"); sys.exit(len(bad)>0)
