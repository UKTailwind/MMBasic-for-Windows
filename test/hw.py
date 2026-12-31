#!/usr/bin/env python3
"""The chip's registers as a program uses them: builds test/hw.c with the SDK and runs it (its lines say what is wrong)."""
import os, subprocess, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); sys.path.insert(0, os.path.join(ROOT, "tools")); sys.dont_write_bytecode = True
import shot
h = tempfile.mkdtemp(prefix="mmb4w_hw"); wsl = lambda p: subprocess.run(["wsl.exe", "-d", "Ubuntu", "--", "wslpath", "-a", p.replace("\\", "/")], capture_output=True, text=True).stdout.strip()
r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "sdk", "build.py"), os.path.join(h, "hw.app"), os.path.join(HERE, "hw.c")], capture_output=True, text=True); print(r.stdout[-1500:] + r.stderr[-1500:])
m = shot.Run(home=h, port=2591, args=["-local"]); time.sleep(1); m.read(.3); bad = 0
for mode in ("1", "9,16", "8,8"):
    m.send("MODE " + mode); m.read(1); m.send('RUN "hw.app"'); o = m.read(4); print("MODE", mode, "|", " | ".join(l.strip() for l in o.splitlines() if l.strip() and not l.startswith(("RUN", ">", "hw.app")))); bad += " 0 wrong" not in o
m.close(); sys.exit(bad)
