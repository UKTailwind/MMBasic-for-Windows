#!/usr/bin/env python3
"""edit.py [--only 01,05]: the CMM2's scripts for the editor (CMM2V1.5/tests/editor, tools/edit_test.py), as they stand, on MMBasic.exe.
edit.py edit_fm_test | fm_mouse_test | edit_heap_test: that one of the CMM2's tools instead. EDPORT: another port, so that several can run at once. (A part of the scripts begins
with 01 or 03: 04 and 06 RUN what an earlier one has loaded.)"""
import os, runpy, shutil, struct, subprocess, sys, tempfile, time
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); T = os.path.dirname(ROOT).replace("\\", "/") + "/CMM2V1.5/tools"; PORT = int(os.environ.get("EDPORT", "2510"))
if sys.argv[1:2] == ["-p"]: PORT = int(sys.argv[2]); del sys.argv[1:3]           # (edit.py -p PORT ...)
sys.path.insert(0, os.path.join(ROOT, "tools")); sys.path.insert(0, T)
from job import tie, EXENAME, drive
if not os.path.isfile(T + "/edit_test.py"): T = drive("D:/Dropbox/VSCode-STM32/CMM2V1.5/tools"); sys.path.insert(0, T)        # (a copy of this project elsewhere)
import serial
HOME = tempfile.mkdtemp(prefix="mmb4w-edit")
for d in ("e", "c", "snd"): os.makedirs(HOME + "/" + d)         # what those tools find on a board's card
W = 64; rows = b"".join(bytes([x * 4, y * 4, 128]) for y in range(W) for x in range(W))
open(HOME + "/c/bd_24.bmp", "wb").write(struct.pack("<2sIIIIiiHHIIiiII", b"BM", 54 + len(rows), 0, 54, 40, W, W, 1, 24, 0, len(rows), 2835, 2835, 0, 0) + rows)
# (a module that goes on: one looped square sample, its pattern of 64 rows played 60 times)
smp = bytes([64] * 16 + [192] * 16); none = (bytes(22) + struct.pack(">HBBHH", 0, 0, 0, 0, 1)) * 30; pat = bytearray(1024); pat[0:4] = bytes([428 >> 8, 428 & 255, 16, 0])
open(HOME + "/snd/tiny.mod", "wb").write(b"tiny".ljust(20, b"\0") + b"square".ljust(22, b"\0") + struct.pack(">HBBHH", 16, 0, 64, 0, 16) + none + bytes([60, 127]) + bytes(128) + b"M.K." + bytes(pat) + smp)
p = tie(subprocess.Popen([os.path.join(ROOT, EXENAME), "-mute", "-local", "-port", str(PORT), "-console", "-home", HOME, "-log", HOME + ".log"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, **({"creationflags": 0x08000000} if os.name == "nt" else {})))
time.sleep(1.5)
from serial.urlhandler.protocol_socket import Serial as Socket
class Port(Socket):
    out_waiting = 0
    def __init__(s, port=None, baud=0, timeout=None, **k): super().__init__("socket://127.0.0.1:%d" % PORT, timeout=timeout)
    def set_buffer_size(s, *a, **k): pass
serial.Serial = Port
tool = sys.argv.pop(1) if len(sys.argv) > 1 and sys.argv[1][:1] != "-" else "edit_test"
sys.argv = [T + "/" + tool + ".py"] + (["--port", "COM1"] if tool == "edit_test" else ["COM1"]) + sys.argv[1:]
try: runpy.run_path(T + "/" + tool + ".py", run_name="__main__")
finally:
    print("exe", p.poll()); p.kill(); p.wait(); shutil.rmtree(HOME, ignore_errors=True)
    if os.path.exists(HOME + ".log"): os.remove(HOME + ".log")
