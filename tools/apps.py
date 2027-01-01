#!/usr/bin/env python3
"""apps.py [--own] NAME [...] [-- make.py's own arguments]: the CMM2's apps (../CMM2V1.5/apps/NAME) built for MMBasic for Windows.

Each app's folder is copied to ~/mmb4w-build/repo/apps/NAME in WSL, a tree laid out as the CMM2's repository is, with this SDK as its
tools/sdk; the lines that PATCHES names are changed (the hardware the app reaches for itself), and its own make.py is run there. What it
makes (.app, .mod) comes back to apps/NAME. The CMM2's repository is only read.
CMM2=FOLDER names it, if it is not beside this one: one in which the CMM2's apps have been built, as some of their sources are fetched then.
--own: MMBasic's own modules (OWN in app_patches.py: SQL, speech, fonts...), made also as objects, own/NAME.o, for build.py to put in the exe."""
import glob, os, platform, re, shutil, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LINUX = "--linux" in sys.argv        # for MMBasic for Linux: to apps-linux/ (its processor)/NAME, and lin/own-(its processor)
if os.name == "nt": sys.exit(subprocess.run(["wsl.exe", "-d", "Ubuntu", "--cd", ROOT, "--", "python3", "tools/apps.py"] + sys.argv[1:], env=dict(os.environ, MSYS_NO_PATHCONV="1", WSLENV="CMM2/p:" + os.environ.get("WSLENV", ""))).returncode)
sys.path.insert(0, os.path.join(ROOT, "tools"))
from app_patches import PATCHES, TREE, PLACE, NEEDS, MAKE, OWN
CMM2 = os.environ.get("CMM2") or os.path.join(os.path.dirname(ROOT), "CMM2V1.5"); KEEP = not os.path.isdir(CMM2 + "/Src")    # (a copy of this folder on its own: with the apps as they were last fetched)
HOME = os.path.expanduser("~/mmb4l-build" if LINUX else "~/mmb4w-build"); REPO = HOME + "/repo"; ARCH = (os.environ.get("MMB_ARCH") or platform.machine())
if LINUX: os.environ["MMB4L"] = "1"
def link(a, b):
    os.makedirs(os.path.dirname(b), exist_ok=True)
    if not os.path.islink(b): os.symlink(a, b)
def fetch(name):
    src = os.path.join(os.path.normpath(os.path.join(ROOT, PLACE[name])) if name in PLACE else CMM2, "apps", name); dst = os.path.join(REPO, "apps", name)
    first = os.path.join(os.path.dirname(REPO), "first", name)          # the files to be changed, as they were
    if name in TREE:
        src, parts = TREE[name]; src = os.path.expanduser(src)
        if not os.path.isdir(src) and not (LINUX and os.path.isdir(dst)): sys.exit("no such tree: " + src)
        if not os.path.isdir(src):              # (the Pi has a copy of the copy)
            if os.path.isdir(first): subprocess.run(["rsync", "-rt", first + "/", dst + "/"], check=True)
        else:
            os.makedirs(dst, exist_ok=True); shutil.rmtree(first, ignore_errors=True)
            subprocess.run(["rsync", "-rtRl", "--delete", "--exclude=/ports/*/build*", "--exclude=/ports/*/win.*", "--exclude=__pycache__", "--exclude=.git"] + [x for x in parts.split() if os.path.exists(os.path.join(src, x))] + [dst + "/"], cwd=src, check=True)
        shutil.copyfile(os.path.join(ROOT, "tools", "make_%s.py" % name), os.path.join(dst, "make.py"))
    elif KEEP and os.path.isdir(dst):
        if os.path.isdir(first): subprocess.run(["rsync", "-rt", first + "/", dst + "/"], check=True)
    else:
        if not os.path.isdir(src): sys.exit("no such app: " + name)
        os.makedirs(dst, exist_ok=True)
        subprocess.run(["rsync", "-rt", "--delete", *([] if name == "curl" else ["--exclude=/out"]), "--exclude=/regex", "--exclude=__pycache__", "--exclude=*.pyc", src + "/", dst + "/"], check=True)     # (regex: scim's make.py fetches it, and asks no more than once)
        shutil.rmtree(first, ignore_errors=True)
    for f in PATCHES.get(name, {}):
        o = os.path.join(first, f)
        if not os.path.exists(o): os.makedirs(os.path.dirname(o), exist_ok=True); shutil.copy2(os.path.join(dst, f), o)
    for f, edits in PATCHES.get(name, {}).items():
        p = os.path.join(dst, f); s = open(p, encoding="utf-8", errors="surrogateescape", newline="").read(); t = os.stat(p); nl = "\r\n" if "\r\n" in s else "\n"; s = s.replace("\r\n", "\n")
        for e in edits:
            if e[0] == "sub":
                n = s.count(e[1])
                if n != (e[3] if len(e) > 3 else 1): sys.exit("%s/%s: %d of %r" % (name, f, n, e[1][:60]))
                s = s.replace(e[1], e[2])
            else:
                s, n = re.subn(e[1], e[2], s)
                if len(e) > 3 and n != e[3] or not n: sys.exit("%s/%s: %d of /%s/" % (name, f, n, e[1][:60]))
        open(p, "w", encoding="utf-8", errors="surrogateescape", newline="").write(s.replace("\n", nl)); os.utime(p, (t.st_atime, max(t.st_mtime, os.path.getmtime(os.path.join(ROOT, "tools", "app_patches.py")))))
def main():
    a = [x for x in sys.argv[1:] if x not in ("--linux", "--nosdk")]; extra = []
    if "--own" in a: a.remove("--own"); os.environ["MMB4W_OWN"] = ",".join(OWN.values()); a = a or list(OWN)
    if "--" in a: extra = a[a.index("--") + 1:]; a = a[:a.index("--")]
    for x in ("tools/sdk", "Inc") if "--nosdk" not in sys.argv else ():              # (copies, not links: the compiler reads them thousands of times, and Windows' disk is slow from here)
        d = os.path.join(REPO, x)
        if os.path.islink(d): os.unlink(d)
        os.makedirs(d, exist_ok=True); subprocess.run(["rsync", "-rtp", "--delete", "--exclude=__pycache__", os.path.join(ROOT, x) + "/", d + "/"], check=True)
    shutil.copy2(os.path.join(ROOT, "core", "Inc", "dr_mp3.h"), os.path.join(REPO, "Inc"))         # (the radio takes it from there)
    d = os.path.join(REPO, "Drivers")
    if os.path.islink(d): os.unlink(d)
    if not KEEP: subprocess.run(["rsync", "-rt", "--include=*/", "--include=*.h", "--exclude=*", os.path.join(CMM2, "Drivers") + "/", d + "/"], check=True)
    os.makedirs(os.path.join(REPO, "Src"), exist_ok=True)       # (cc's make.py writes a file for the firmware there)
    bad = 0
    for name in a:
        for n in NEEDS.get(name, []): fetch(n)
        fetch(name); d = os.path.join(REPO, "apps", name)
        r = subprocess.run([sys.executable, "make.py"] + (extra or MAKE.get(name, [])), cwd=d)
        if r.returncode and not glob.glob(d + "/out/**/" + OWN.get(name, "?"), recursive=True): print("%s: make.py failed" % name); bad += 1; continue
        out = os.path.join(ROOT, "apps-linux/" + ARCH if LINUX else "apps", name); os.makedirs(out, exist_ok=True)
        for f in glob.glob(d + "/out/**/*.app", recursive=True) + glob.glob(d + "/out/**/*.mod", recursive=True):
            if open(f, "rb").read(4)[:4 if LINUX else 2] == (b"\x7fELF" if LINUX else b"MZ"): shutil.copyfile(f, os.path.join(out, os.path.basename(f)))
        print("%s: %s" % (name, " ".join(sorted(os.listdir(out)))))
    if os.environ.get("MMB4W_OWN"):
        own = os.path.join(ROOT, "lin", "own-" + ARCH) if LINUX else os.path.join(ROOT, "own"); os.makedirs(own, exist_ok=True)
        for f in glob.glob(HOME + "/own/*.o"): shutil.copyfile(f, os.path.join(own, os.path.basename(f)))
    return bad
if __name__ == "__main__": sys.exit(main())
