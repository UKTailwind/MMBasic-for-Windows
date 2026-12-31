#!/usr/bin/env python3
"""A game's mouse: does a program that keeps putting the mouse back in the middle count every move? It moves the PC's own
pointer for half a minute (no clicks, no keys), so leave the mouse alone meanwhile. The last line depends on Windows' pointer
acceleration, and can be 15 % out."""
import sys,os,time,re,ctypes,subprocess,socket
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0,os.path.join(ROOT,"tools")); sys.dont_write_bytecode=True
import shot; from shot import u,W; from job import tie
import tempfile; HOME=tempfile.mkdtemp(prefix="mmb4w-mouse")
open(HOME+"/rel.bas","w").write('''MODE 1,8
CONTROLLER MOUSE OPEN 2
MOUSE SET 2,400,300:PAUSE 100
DO
x=DEVICE(MOUSE 2,X):y=DEVICE(MOUSE 2,Y)
IF x<>400 OR y<>300 THEN MOUSE SET 2,400,300:INC a,x-400:INC b,y-300:INC n
IF x-400>m THEN m=x-400
LOOP UNTIL INKEY$<>""
PRINT "sum";a;b;" moves";n;" largest";m
''')
k=ctypes.windll.kernel32; old=u.GetForegroundWindow(); pos=W.POINT(); u.GetCursorPos(ctypes.byref(pos))
exe=sys.argv[1] if len(sys.argv)>1 else os.path.join(ROOT,"MMBasic.exe")
p=tie(subprocess.Popen([exe,"-mute","-local","-port","2683","-home",HOME,"-testplace"])); h=shot.window(p.pid); time.sleep(1.5)
u.SetWindowPos.argtypes=[W.HWND,W.HWND]+[ctypes.c_int]*4+[W.UINT]; u.SetWindowPos(h,W.HWND(-1),0,0,0,0,0x13); time.sleep(.5)   # over the others, not in front
s=socket.create_connection(("127.0.0.1",2683),2); s.settimeout(.05)
def rd(t):
    o=b""; e=time.time()+t
    while time.time()<e:
        try: o+=s.recv(65536)
        except OSError: pass
    return o.decode("latin-1")
try:
    if 1:
        rd(.3); c=W.RECT(); u.GetClientRect(h,ctypes.byref(c)); print("client",c.right,c.bottom)
        def go(steps,d,ms):
            for i in range(steps):
                u.mouse_event(1,d,0,0,0); e=time.perf_counter()+ms/1000
                while time.perf_counter()<e: pass
        for steps,d,ms in ((200,3,8),(60,12,8),(300,2,2),(600,1,1)):
            q=W.POINT(300,900); u.ClientToScreen(h,ctypes.byref(q)); u.SetCursorPos(q.x,q.y); time.sleep(.3)
            go(steps,d,ms); time.sleep(.2); r=W.POINT(); u.GetCursorPos(ctypes.byref(r)); ref=(r.x-q.x)*800/c.right
            q=W.POINT(1200,900); u.ClientToScreen(h,ctypes.byref(q)); u.SetCursorPos(q.x,q.y); time.sleep(.2)
            s.sendall(b'RUN "rel.bas"\r'); rd(1); go(steps,d,ms); time.sleep(.3); s.sendall(b"x"); o=rd(.8)
            print(steps,"steps of",d,"each",ms,"ms: should be %.0f"%ref,"|",re.findall(r"sum.*",o))
finally:
    p.kill(); u.SetCursorPos(pos.x,pos.y)
