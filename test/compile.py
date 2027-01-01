"""compile.py [EXE PORT NAME]: OPTION COMPILE ON is taken and ignored (the compiler's stream is for 32-bit addresses): programs run with it, in one MMBasic; then what a restart keeps"""
import sys,os,re,tempfile,time
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),".."); sys.path.insert(0,R+"/tools"); from conport import Con
E,port,name=(sys.argv[1],int(sys.argv[2]),sys.argv[3]) if len(sys.argv)>3 else (os.path.join(R,"mmbasic" if os.name=="posix" else "MMBasic.exe"),3600,"OPTION COMPILE ON"); bad=0; h=tempfile.mkdtemp(); S=lambda b: re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]","",b).replace("\r",""); out=[]
P={"print":('Print "hello"',"hello"),"for":('Dim integer i, n\nFor i = 1 To 1000 : n = n + i : Next\nPrint n',"500500"),
"strings":('Dim string a$ = "abc"\nDim integer i\nFor i = 1 To 5 : a$ = a$ + Str$(i) : Next\nPrint a$',"abc12345"),
"subs":('Option Explicit\nDim float x\nx = f(3)\ns x\nPrint "r"; x\nEnd\nFunction f(a)\n f = a * 2\nEnd Function\nSub s(b)\n b = b + 1\nEnd Sub',"r 7"),
"arrays":('Dim integer a(10), i\nFor i = 0 To 10 : a(i) = i * i : Next\nFor i = 10 To 0 Step -1 : If a(i) = 25 Then Print "found"\nNext',"found"),
"inside":('Option Compile On\nDim integer i\nDo While i < 50 : Inc i : Loop\nPrint "i"; i',"i 50"),
"picomite":('Option Picomite HDMI\nDim integer i, t\nFor i = 1 To 30 : t = t + i : Next\nPrint "t"; t',"t 465"),
"draw":('CLS\nDim integer i\nFor i = 1 To 100 : Line 0, 0, i * 3, 200, 1, RGB(red) : Circle i, i, 5 : Next\nPrint "drawn"',"drawn")}
def start():
    c=Con(port=port,exe=E,home=h,args=["-mute","-local","-console"]); c.read(4); return c
def say(c,l,t=1.5): return S(c.cmd(l,t)).split("\n",1)[-1].rsplit("\n>",1)[0].strip()
c=start(); out.append("COMPILE ON says %r, a wrong word %r, LIST %r"%(say(c,"OPTION COMPILE ON"),say(c,"OPTION COMPILE MAYBE"),[x for x in say(c,"OPTION LIST",2).split("\n") if "COMPILE" in x]))
for k,(t,w) in P.items():
    open(h+"/t.bas","w",newline="\r\n").write(t)
    try: o=say(c,'RUN "t.bas"',4)
    except Exception as x: o="EXC "+repr(x)[:60]
    ok=w in o and "crash" not in o; out.append("  %-9s %s"%(k,"right" if ok else "WRONG "+repr(o[-150:])))
    if not ok:
        bad+=1
        try: c.close()
        except Exception: pass
        time.sleep(.5); port+=10; c=start(); say(c,"OPTION COMPILE ON")
out.append("MM.INFO(COMPILE) "+repr(say(c,"? MM.INFO(COMPILE)"))); 
try: c.close()
except Exception: pass
port+=10; c=start(); out.append("after a restart: MM.INFO(COMPILE) %r, LIST %r"%(say(c,"? MM.INFO(COMPILE)"),[x for x in say(c,"OPTION LIST",2).split("\n") if "COMPILE" in x])); c.close()
print(name+"\n"+"\n".join(out)+"\n%d wrong"%bad,flush=True); sys.exit(bool(bad))
