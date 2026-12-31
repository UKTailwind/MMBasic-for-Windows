#!/usr/bin/env python3
"""nnfiles.py FOLDER: what the conformance suite's native/nn.bas wants on drive A: in nn/models and nn/pics, from the CMM2's apps/nn (its models, its PC reference
program for the outputs, TinyMaix's pictures)."""
import os, shutil, subprocess, sys
from PIL import Image
NN = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "CMM2V1.5", "apps", "nn"))
if not os.path.isdir(NN): NN = "D:/Dropbox/VSCode-STM32/CMM2V1.5/apps/nn"        # (a copy of this project elsewhere)
EX = os.path.join(NN, "TinyMaix", "examples")
def main(out):
    M, P = os.path.join(out, "models"), os.path.join(out, "pics"); shutil.copytree(os.path.join(NN, "out", "models"), M, dirs_exist_ok=True); os.makedirs(P, exist_ok=True)
    w = lambda p: "/mnt/" + os.path.abspath(p)[0].lower() + os.path.abspath(p)[2:].replace("\\", "/"); tm = w(os.path.join(NN, "out", "tm"))
    sh = "set -e; e=$(mktemp); gcc -O2 -w -ffp-contract=off -DTM_ARCH=0 -DTM_OPT_LEVEL=1 -I %s %s %s -lm -o $e\n" % (tm, w(os.path.join(NN, "ref", "nnref.c")), " ".join(tm + "/" + f for f in os.listdir(os.path.join(NN, "out", "tm")) if f.endswith(".c")))
    for f in sorted(os.listdir(M)):
        if f.endswith(".raw"): sh += "$e %s/%s.tmdl %s/%s %s/%s.ref > /dev/null\n" % (w(M), f.split("_")[0], w(M), f, w(M), f[:-4])
    subprocess.run(["wsl.exe", "-d", "Ubuntu", "--", "bash", "-s"], input=sh.encode(), check=True)
    Image.frombytes("L", (28, 28), open(M + "/mnist_2.raw", "rb").read()).save(P + "/mnist2.png")
    Image.frombytes("RGB", (128, 128), open(M + "/mbnet128_tiger.raw", "rb").read()).save(P + "/tiger128.png")
    t = Image.open(EX + "/mbnet/tiger.bmp").convert("RGB")
    t.resize((224, 224), Image.LANCZOS).save(P + "/tiger224.jpg", quality=92); t.resize((1024, 1024), Image.LANCZOS).save(P + "/tiger1k.jpg", quality=92)
    for n in ("0389", "2992", "0250"): shutil.copy(EX + "/vww/pic/COCO_train2014_00000000%s.jpg" % n, P + "/vww%s.jpg" % n)
if __name__ == "__main__": main(sys.argv[1])
