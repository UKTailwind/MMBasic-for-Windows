#!/usr/bin/env python3
"""oddkeys.py (by xs.sh): an on-screen keyboard's keys, numbered as it likes: the hidden screen is given such a list, those numbers are pressed, and then the real list again."""
import os, re, subprocess, sys, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools")); import xshot
r = xshot.Run(port=2461, args=["-local", "-testkeys"]); r.read(4); strip = lambda s: re.sub(r"\x1b\[[0-9;?]*[A-Za-z]", "", s); bad = 0
real = subprocess.run(["xmodmap", "-pke"], env=r.k.env, capture_output=True, text=True).stdout
def types(text, want):
    global bad
    for ch in text: r.k.do("key", str(num[ch])); time.sleep(.03)          # (the same key twice within 25 ms counts once, as on the CMM2)
    got = strip(r.read(2)); ok = want in got; bad += not ok; print("%-28s %s" % (text.strip(), "ok" if ok else "WRONG %r" % got[-160:]))
names = {" ": "space", "\r": "Return", '"': "quotedbl", ",": "comma", "*": "asterisk", "!": "exclam", "?": "question", "$": "dollar", "(": "parenleft", ")": "parenright", "#": "numbersign", "@": "at", "=": "equal", ":": "colon"}
line = '? "Hello, WORLD!",6*7:?#0,ucase$("q@z")\r'; num = {c: 10 + i for i, c in enumerate(dict.fromkeys(line))}
subprocess.run(["xmodmap", "-"], input="".join("keycode %d = %s %s\n" % (n, names.get(c, c), names.get(c, c)) for c, n in num.items()), text=True, env=r.k.env, check=True); time.sleep(.6)
types(line, "Hello, WORLD!")
subprocess.run(["xmodmap", "-"], input=real, text=True, env=r.k.env); time.sleep(.6)
r.text('? "The real one again: " 1+2'); r.key("Return"); got = strip(r.read(2)); ok = "again:  3" in got; bad += not ok; print("the real keyboard after it    %s" % ("ok" if ok else "WRONG %r" % got[-160:]))
print("on-screen" in r.logged() and "the log tells of it" or "WRONG: not seen as one"); r.close(); print("%d wrong" % bad); sys.exit(bool(bad))
