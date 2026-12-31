#!/usr/bin/env python3
"""programs.py [name,name...]: the CMM2 repo's other BASIC programs (its games, demos and tests: programs.lst) on MMBasic.exe, muted, six at
a time, each in a copy of its folder. What each printed is in %TEMP%/mmb4w/allbas, its pictures are %TEMP%/mmb4w/card_NAMEn.png. About 90 s.
There is no right or wrong here: read what it says of each. programs.lst says which errors are to be expected."""
import sys,os,time,re,shutil,threading,queue,glob
T=os.path.join(os.environ["TEMP"],"mmb4w"); HERE=os.path.dirname(os.path.abspath(__file__)).replace("\\","/"); ROOT=os.path.dirname(HERE); sys.path.insert(0,ROOT+"/tools"); sys.dont_write_bytecode=True
import shot
R=os.path.dirname(ROOT)+"/CMM2V1.5/"; 
from job import EXENAME, drive
if not os.path.isdir(R+"games"): R=drive("D:/Dropbox/VSCode-STM32/CMM2V1.5/")                  # (a copy of this project elsewhere)
if os.name=="nt": import ctypes; b=ctypes.create_unicode_buffer(300); ctypes.windll.shell32.SHGetFolderPathW(0,5,0,0,b); DOC=b.value.replace("\\","/")+"/MMBasic/"
else: DOC=drive("D:/Users/peter/Documents/MMBasic/")                        # (a program or module there is Windows': ours goes over it)
OUT=T+"/allbas"; os.makedirs(OUT,exist_ok=True)
# name | folder copied | its place on A: | program | lines before | script (~keys, %wait, @picture)
G="%6 @1 ~{ENTER} %3 @2 ~ %3 @3 ~{RIGHT} %2 ~{LEFT} %1 ~{UP} %1 @4"
P=[l.split("|") for l in open(HERE+"/programs.lst").read().split("\n") if l and l[0]!="#"]
only=sys.argv[1].split(",") if len(sys.argv)>1 else None; EXE=ROOT+"/"+EXENAME; Q=queue.Queue(); res={}; lock=threading.Lock()
strip=lambda s: re.sub(r"\x1b\[[0-9;?]*[A-Za-z]|\x1b[()][0-9A-B]|\x1b[=>78]","",s)
def one(k,l):
    name,src,place,prog,pre,script=[x.strip() for x in l]; home=OUT+"/h_"+name; shutil.rmtree(home,ignore_errors=True); os.makedirs(home)
    for s in src.split(";"):
        a,_,b=s.partition(">"); a=a.replace("DOC/",DOC) if a[:4]=="DOC/" else R+a; d=home+"/"+(b or place)
        if os.path.isdir(a): shutil.copytree(a,d,dirs_exist_ok=True,ignore=shutil.ignore_patterns("original","host","TinyMaix","mnist","__pycache__","*.exe"))
        else: os.makedirs(d,exist_ok=True); shutil.copy(a,d)
    if os.name!="nt":
        for q,_,fs in os.walk(home):
            for f in fs:
                if f.lower().endswith((".mod",".app")):
                    m=glob.glob(ROOT+"/apps-linux/*/*/"+f); os.remove(q+"/"+f)
                    if m: shutil.copy(m[0],q)
    r=shot.Run(exe=EXE,home=home,port=2700+[x[0] for x in P].index(l[0])+(int(time.time())%7)*100,args=["-local"]); time.sleep(.8); r.read(.2); o=""
    for p in [x for x in pre.split(";") if x]: r.send(p); o+=r.read(1.2)
    if place: r.send('CHDIR "A:/%s"'%place); r.read(.3)
    r.send(prog if prog.startswith("RUN") else 'RUN "%s"'%prog); shots=[]; res0=o; o=''
    for w in re.findall(r"\S+",script or G):
        if w[0]=="%": o+=r.read(float(w[1:]))
        elif w[0]=="!":                                               # until the prompt is back, or so many seconds
            e=time.time()+float(w[1:])
            while time.time()<e and not re.search(r"\n> ?$",strip(o)) and r.p.poll() is None: o+=r.read(.3)
        elif w[0]=="@": f=T+"/card_%s%s.png"%(name,w[1:]); shot.shot(r.h,f); shots.append(name+w[1:])
        elif w[0]=="~": shot.typed(r.h,w[1:] or " ")
        elif w[0]=="$": r.send(w[1:].replace("_"," "))
    o=strip(res0+'\n'+o); ex=r.p.poll(); r.close(); open(OUT+"/%s.txt"%name,"w",encoding="utf-8").write(o); L=open(r.log,errors="replace").read() if os.path.exists(r.log) else ""
    er=re.findall(r"(?:\[\d+\][^\n]*\n)?[^\n]*Error[^\n]*|[^\n]*Restarted after a crash[^\n]*",o); ended=bool(re.search(r"\n> ?$",o))
    with lock: res[name]=(ex,ended,er); print("%-14s exit %s %-8s %s | %s"%(name,ex,"ended" if ended else "running","; ".join(x.strip()[:150] for x in er[:3]) or "no error",o.strip().replace("\r","").split("\n")[-2 if ended else -1][:90]),flush=True)
def work(k):
    while True:
        try: l=Q.get_nowait()
        except queue.Empty: return
        try: one(k,l)
        except Exception as e: print(l[0],"RUNNER",repr(e),flush=True)
for l in P:
    if not only or l[0].strip() in only: Q.put(l)
t=[threading.Thread(target=work,args=(k,)) for k in range(int(os.environ.get("PROGS","6")))]; [x.start() for x in t]; [x.join() for x in t]
