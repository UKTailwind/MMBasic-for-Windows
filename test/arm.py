"""arm.py [-n N] [--seed S] [--keep]: the interpreter of ARM code (win/arm.c) against QEMU's ARM (qemu-arm in WSL), instruction by instruction: made-up instructions of
every kind that it knows, each with 8 sets of made-up numbers: the registers, the flags, the memory and the FPU's registers must be the same, bit for bit.
N: how many of each kind (default 60). Three times: as it runs a CSUB, as it runs code that is made ready while it goes, and with arm.c's own multiply-add."""
import argparse, collections, os, random, shutil, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REGS = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14]
Kind = collections.namedtuple("Kind", "name bits fix ok fp base index")
kinds = []


def add(name, bits, fix=None, ok=None, fp=0, base=None, index=None):
    """bits: the instruction's, 0 and 1 as they are; a letter is a field. Fields n d m t a h are registers: of 4 bits never SP or PC. fix: a field's values to
    choose from; ok: a check of the fields; base, index: the fields of the registers that make an address"""
    bits = bits.replace(" ", "")
    assert len(bits) in (16, 32), (name, len(bits))
    kinds.append(Kind(name, bits, fix or {}, ok, fp, base, index))


def make(k, rng):
    """one instruction of the kind: its halfwords and its fields"""
    n = collections.Counter(c for c in k.bits if c not in "01")
    while True:
        f = {}
        for c, w in n.items():
            if c in k.fix: f[c] = rng.choice(k.fix[c])
            elif c in "ndmtah" and w == 4: f[c] = rng.choice(REGS)
            else: f[c] = rng.getrandbits(w)
        if k.base and f.get(k.base) in (14,): continue
        if k.index and (f[k.index] == 14 or f[k.index] == f.get(k.base)): continue
        if not k.ok or k.ok(f): break
    left, v = dict(n), 0
    for c in k.bits:
        if c in "01": v = v << 1 | int(c)
        else: left[c] -= 1; v = v << 1 | (f[c] >> left[c] & 1)
    return ([v] if len(k.bits) == 16 else [v >> 16, v & 0xFFFF]), f


def table():
    # Thumb-1
    add("shift #", "000ooiiiiimmmddd", {"o": [0, 1, 2]})
    add("add/sub 3", "00011ooiiinnnddd")
    add("mov/cmp/add/sub #", "001oodddiiiiiiii")
    add("alu", "010000oooommmddd")
    add("add hi", "01000100emmmmddd", {"e": [0]}); add("add hi 2", "010001001mmmmddd", {"d": range(5)})
    add("cmp hi", "01000101emmmmddd", {"e": [0]}); add("mov hi", "010001101mmmmddd", {"d": range(5)}); add("mov lo", "010001100mmmmddd")
    add("mov pc", "0100011001111ddd"); add("add pc", "0100010001111ddd")
    add("ldr literal", "01001dddiiiiiiii", {"i": range(4)})
    add("ldst reg", "0101ooommmnnnttt", base="n", index="m")
    add("ldst #", "011ooiiiiinnnttt", {"i": range(16)}, base="n"); add("ldsth #", "1000oiiiiinnnttt", {"i": range(16)}, base="n")
    add("ldst sp", "1001otttiiiiiiii", {"i": range(32)}); add("adr", "10100dddiiiiiiii"); add("add sp #", "10101dddiiiiiiii")
    add("sp #", "10110000oiiiiiii", {"i": range(28)})
    add("push", "1011010eiiiiiiii", ok=lambda f: f["e"] or f["i"]); add("pop", "10111100iiiiiiii", ok=lambda f: f["i"])
    add("extend", "10110010oommmddd"); add("rev16", "10111010oommmddd", {"o": [0, 1, 3]})
    add("stm", "11000nnniiiiiiii", ok=lambda f: f["i"] and not f["i"] >> f["n"] & 1, base="n")
    add("ldm", "11001nnniiiiiiii", ok=lambda f: f["i"], base="n")
    # data and a constant, or a shifted register
    good = lambda f: not (0 < (f["i"] >> 8) < 4 and not f["i"] & 255)
    add("dp #", "11110i0oooosnnnn 0iiiddddiiiiiiii", {"o": [0, 1, 2, 3, 4, 8, 10, 11, 13, 14]}, good)
    add("mov/mvn #", "11110i00o1cs1111 0iiiddddiiiiiiii", {"o": [0], "c": [0, 1]}, good)
    add("tst.. #", "11110i0oooo1nnnn 0iii1111iiiiiiii", {"o": [0, 4, 8, 13]}, good)
    add("dp reg", "1110101oooosnnnn 0iiiddddiikkmmmm", {"o": [0, 1, 2, 3, 4, 8, 10, 11, 13, 14]})
    add("mov reg", "11101010010s1111 0iiiddddiikkmmmm"); add("mvn reg", "11101010011s1111 0iiiddddiikkmmmm")
    add("tst.. reg", "1110101oooo1nnnn 0iii1111iikkmmmm", {"o": [0, 4, 8, 13]})
    add("addw", "11110i100000nnnn 0iiiddddiiiiiiii"); add("subw", "11110i101010nnnn 0iiiddddiiiiiiii")
    add("adr.w", "11110i1000001111 0iiiddddiiiiiiii"); add("adr.w -", "11110i1010101111 0iiiddddiiiiiiii")
    add("movw", "11110i100100jjjj 0iiiddddiiiiiiii"); add("movt", "11110i101100jjjj 0iiiddddiiiiiiii")
    add("bfx", "11110011x100nnnn 0jjjddddjj0wwwww", ok=lambda f: f["j"] + f["w"] < 32)
    add("bfi", "111100110110nnnn 0jjjddddjj0wwwww", ok=lambda f: f["w"] >= f["j"]); add("bfc", "1111001101101111 0jjjddddjj0wwwww", ok=lambda f: f["w"] >= f["j"])
    add("sat", "11110011x0k0nnnn 0jjjddddjj0wwwww", ok=lambda f: not f["k"] or f["j"]); add("sat16", "11110011x010nnnn 0000dddd0000wwww")
    add("pkh", "111010101100nnnn 0iiiddddiik0mmmm")
    # registers
    add("shift reg", "111110100ttsnnnn 1111dddd0000mmmm", {"t": range(4)})
    add("extend.w", "111110100ooo1111 1111dddd10rrmmmm", {"o": range(6)}); add("extend add", "111110100ooonnnn 1111dddd10rrmmmm", {"o": range(6)})
    add("lanes", "111110101ooonnnn 1111dddd0kkkmmmm", {"o": [0, 1, 2, 4, 5, 6], "k": [0, 1, 2, 4, 5, 6]})
    add("qadd", "111110101000nnnn 1111dddd10kkmmmm"); add("sel", "111110101010nnnn 1111dddd1000mmmm")
    same = lambda f: f["n"] == f["m"]
    add("rev", "111110101001nnnn 1111dddd10kkmmmm", ok=same); add("clz", "111110101011nnnn 1111dddd1000mmmm", ok=same)
    ra = {"a": REGS + [15]}
    add("mla", "111110110000nnnn aaaadddd0000mmmm", ra); add("mls", "111110110000nnnn aaaadddd0001mmmm")
    add("smlaxy", "111110110001nnnn aaaadddd00kkmmmm", ra); add("smlad", "111110110oo0nnnn aaaadddd000kmmmm", dict(ra, o=[1, 2])); add("smlawy", "111110110011nnnn aaaadddd000kmmmm", ra)
    add("smmla", "111110110101nnnn aaaadddd000kmmmm", ra); add("smmls", "111110110110nnnn aaaadddd000kmmmm"); add("usad8", "111110110111nnnn aaaadddd0000mmmm", ra)
    two = lambda f: f["h"] != f["d"]
    add("mull", "111110111oo0nnnn hhhhdddd0000mmmm", ok=two); add("div", "1111101110o1nnnn 1111dddd1111mmmm"); add("umaal", "111110111110nnnn hhhhdddd0110mmmm", ok=two)
    add("smlalxy", "111110111100nnnn hhhhdddd10kkmmmm", ok=two); add("smlald", "11111011110onnnn hhhhdddd110kmmmm", ok=two)
    # memory
    far = lambda f: f["t"] != f["n"]
    add("ldst.w #", "111110001oolnnnn tttt0000iiiiiiii", {"o": [0, 1, 2], "i": range(64)}, base="n"); add("lds.w #", "1111100110o1nnnn tttt0000iiiiiiii", {"i": range(64)}, base="n")
    add("ldst.w -#", "111110000oolnnnn tttt1100iiiiiiii", {"o": [0, 1, 2], "i": range(64)}, base="n"); add("lds.w -#", "1111100100o1nnnn tttt1100iiiiiiii", {"i": range(64)}, base="n")
    add("ldst.w wb", "111110000oolnnnn tttt1pu1iiiiiiii", {"o": [0, 1, 2], "i": range(64)}, far, base="n"); add("lds.w wb", "1111100100o1nnnn tttt1pu1iiiiiiii", {"i": range(64)}, far, base="n")
    add("ldst.w reg", "111110000oolnnnn tttt000000iimmmm", {"o": [0, 1, 2]}, base="n", index="m"); add("lds.w reg", "1111100100o1nnnn tttt000000iimmmm", base="n", index="m")
    add("ldr.w literal", "11111000u1011111 tttt0000000000ii"); add("ldrb.w literal", "11111000u0011111 tttt00000000iiii"); add("ldrsh.w literal", "11111001u0111111 tttt000000000ii0")
    dd = lambda f: f["t"] != f["d"] and f["t"] != f["n"] and f["d"] != f["n"]
    add("ldrd", "11101001u1wlnnnn ttttdddd000iiiii", ok=dd, base="n"); add("ldrd post", "11101000u11lnnnn ttttdddd000iiiii", ok=dd, base="n"); add("ldrd literal", "1110100111011111 ttttdddd0000000i", ok=lambda f: f["t"] != f["d"])
    many = lambda f: bin(f["i"]).count("1") > 1 and not f["i"] >> f["n"] & 1 and not f["i"] & 0x2000
    add("ldstm.w", "1110100010wlnnnn 0iiiiiiiiiiiiiii", ok=many, base="n"); add("ldstmdb", "1110100100wlnnnn 0iiiiiiiiiiiiiii", ok=many, base="n")
    add("lda", "111010001101nnnn tttt1111100o1111", {"o": [0, 1]}, base="n"); add("lda word", "111010001101nnnn tttt111110101111", base="n"); add("stl", "111010001100nnnn tttt111110oo1111", {"o": [0, 1, 2]}, base="n")
    # the FPU: v, 1 for doubles
    for v, fp in (("1", 1), ("0", 2)):
        D, N, M = ("0", "0", "0") if v == "1" else ("D", "N", "M")
        what = " f64" if v == "1" else " f32"
        three = lambda name, o1, o2, top="11101110": add(name + what, top + o1[0] + D + o1[1:] + "xxxx yyyy101" + v + N + o2 + M + "0zzzz", fp=fp)
        three("vmla", "000", "0"); three("vmls", "000", "1"); three("vnmls", "001", "0"); three("vnmla", "001", "1"); three("vmul", "010", "0"); three("vnmul", "010", "1")
        three("vadd", "011", "0"); three("vsub", "011", "1"); three("vdiv", "100", "0")
        three("vfnms", "101", "0"); three("vfnma", "101", "1"); three("vfma", "110", "0"); three("vfms", "110", "1")
        for c in ("00", "01", "10", "11"): three("vsel " + c, "0" + c, "0", "11111110")
        three("vmaxnm", "100", "0", "11111110"); three("vminnm", "100", "1", "11111110")
        one = lambda name, n, e, top="11101110", d=D, m=M: add(name + what, top + "1" + d + "11" + n + " yyyy101" + v + e + "1" + m + "0zzzz", fp=fp)
        one("vmov", "0000", "0"); one("vabs", "0000", "1"); one("vneg", "0001", "0"); one("vsqrt", "0001", "1"); one("vcmp", "0100", "e")
        add("vcmpz" + what, "111011101" + D + "110101 yyyy101" + v + "e1000000", fp=fp)
        add("vmov #" + what, "111011101" + D + "11iiii yyyy101" + v + "0000jjjj", fp=fp)
        one("vrintr", "0110", "e"); one("vrintx", "0111", "0"); one("vcvt f", "0111", "1", d="D" if v == "1" else "0")
        for r in ("00", "01", "10", "11"): one("vrint " + r, "10" + r, "0", "11111110"); one("vcvt " + r, "11" + r, "e", "11111110", "D")
        one("vcvt from int", "1000", "e", m="M"); one("vcvt to int", "110u", "e", d="D")
        for sz, w in ("0", 16), ("1", 32): add("vcvt fixed" + what + str(w), "111011101" + D + "111o1u yyyy101" + v + sz + "1j0iiii", {}, lambda f, w=w: f["i"] * 2 + f["j"] <= w, fp=fp)
        add("vldst" + what, "11101101u" + D + "0lnnnn yyyy101" + v + "00iiiiii", fp=fp, base="n")
        add("vldm" + what, "111011001" + D + "wlnnnn yyyy101" + v + "0000iii" + ("0" if v == "1" else "i"), None, lambda f, v=v: f["i"] and (f["y"] + f["i"] <= 16 if v == "1" else f["y"] * 2 + f["D"] + f["i"] <= 32), fp=fp, base="n")
        add("vldmdb" + what, "111011010" + D + "1lnnnn yyyy101" + v + "0000iii" + ("0" if v == "1" else "i"), None, lambda f, v=v: f["i"] and (f["y"] + f["i"] <= 16 if v == "1" else f["y"] * 2 + f["D"] + f["i"] <= 32), fp=fp, base="n")
    add("vpush", "1110110100101101 yyyy101100000ii0", None, lambda f: f["i"] and f["y"] + f["i"] <= 16, fp=1); add("vpop", "1110110010111101 yyyy101100000ii0", None, lambda f: f["i"] and f["y"] + f["i"] <= 16, fp=1)
    add("vmov s", "11101110000lxxxx tttt1010N0010000", fp=2); add("vmov d r r", "11101100010lnnnn tttt10110001zzzz", ok=far, fp=1)
    add("vmov s s r r", "11101100010lnnnn tttt101000M1zzzz", ok=lambda f: f["t"] != f["n"] and f["z"] < 15, fp=2); add("vmov d[x]", "1110111000kl xxxx tttt101100010000".replace(" x", "x"), fp=1)


def code(hw):
    return list(hw) + [0xBF00] * (24 - len(hw))


def cases(rng, n):
    """(name, halfwords, fp, base, index) of each case"""
    for k in kinds:
        for _ in range(n):
            hw, f = make(k, rng)
            if k.name.startswith("vcmp"): hw = hw + [0xEEF1, 0xFA10]
            yield k.name, hw, k.fp, f[k.base] if k.base else 255, f[k.index] if k.index else 255
    # instructions made conditional: those that change no address, and never a jump
    plain = [k for k in kinds if not k.base and not k.fp and k.name not in ("ldr literal", "adr", "adr.w", "adr.w -", "ldst sp", "sp #", "push", "pop", "mov pc", "add pc", "mov hi", "ldr.w literal", "ldrb.w literal", "ldrsh.w literal", "ldrd literal")]
    fpu = [k for k in kinds if k.fp and not k.base and k.bits.startswith("1110") and k.name not in ("vpush", "vpop")]
    for i in range(n * 30):
        c, count = rng.randrange(14), rng.randint(1, 4)
        mask = 8 >> (count - 1)
        for j in range(count - 1): mask |= rng.getrandbits(1) << (3 - j)
        hw, fp = [0xBF00 | c << 4 | mask], 0
        for _ in range(count):
            k = rng.choice(fpu if i & 1 else plain)
            fp |= k.fp
            hw += make(k, rng)[0]
        yield "it", hw + [0x3001], 1 if fp == 3 else fp, 255, 255
    # jumps: over an instruction or not, short and long, and into and out of a routine
    for _ in range(n * 8):
        a, b, c = rng.randrange(8), rng.randrange(8), rng.randrange(14)
        yield "b<c>", [0x4280 | a << 3 | b, 0xD001 | c << 8, 0x2011, 0x2122, 0x2233], 0, 255, 255
        yield "b<c>.w", [0x4280 | a << 3 | b, 0xF000 | c << 6, 0x8002, 0x2011, 0x2122, 0x2233], 0, 255, 255
        yield "b", [rng.choice([0xE001, 0xE000, 0xE7FF]), 0x2011, 0x2122, 0x2233], 0, 255, 255
        yield "b.w", [0xF000, 0xB802, 0x2011, 0x2122, 0x2233], 0, 255, 255
        yield "cbz", [rng.choice([0xB100, 0xB900]) | 1 << 3 | a, 0x2011, 0x2122, 0x2233], 0, 255, 255
        yield "bl", [0x4676, 0xF000, 0xF802, 0x2122, 0xE001, 0x2011, 0x4770, 0x2233, 0x4677, 0x46B6], 0, 255, 255
        yield "blx", [0xA100 | 2, 0x3101, 0x4788, 0x2222, 0xE001 + 2, 0xBF00, 0x2011, 0x4770, 0xBF00, 0x2333], 0, 255, 255
        yield "tbb", [0x2000 | rng.randrange(3), 0xE8DF, 0xF000, 0x0402, 0x0006, 0x2111, 0xE003, 0x2222, 0xE001, 0x2333, 0xBF00, 0x2444], 0, 255, 255
        yield "tbh", [0x2000 | rng.randrange(3), 0xE8DF, 0xF010, 3, 5, 7, 0x2111, 0xE003, 0x2222, 0xE001, 0x2333, 0xBF00, 0x2444], 0, 255, 255
        yield "loop", [0x2000 | rng.randrange(1, 9), 0x3103, 0x404A, 0x3801, 0xD1FB], 0, 255, 255
        yield "push lr, pop pc", [0x4676, 0xF000, 0xF801, 0xE002, 0xB510, 0x2011, 0xBD10, 0x2233, 0x46B6, 0x4637], 0, 255, 255
        yield "ldrex strex", [0xE850 | a & 3, 0x5F00, 0xE840 | a & 3, 0x6900], 0, a & 3, 255
        yield "ldrex clrex", [0xE850, 0x5F00, 0xF3BF, 0x8F2F, 0xE840, 0x6900], 0, 0, 255
        yield "mrs", [0xF3EF, 0x8000 | a << 8, 0x0EC0 | a << 3 | a], 0, 255, 255
        yield "msr", [0xF020 | a, 0x4080 | a << 8, 0xF380 | a, 0x8800 | rng.choice([0, 0x400])], 0, 255, 255       # (never N and Z together)
        yield "vmsr", [0x0F00, 0x0700, 0xF020, 0x4080, 0xEEE1, 0x0A10, 0xEEF1, 0x1A10, 0xEEF1, 0xFA10], 0, 255, 255
        yield "constant like an IT", [0xE001, 0xBFC9, 0x9999, 0x2011, 0x2122, 0x2233], 0, 255, 255


NAMES = ["r%d" % i for i in range(13)] + ["sp", "lr", "flags"] + ["d%d" % i for i in range(16)] + ["fpu's flags", "memory"]


def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument("-n", type=int, default=60); p.add_argument("--seed", type=int, default=1); p.add_argument("--keep", action="store_true")
    o = p.parse_args(); table(); rng = random.Random(o.seed); there = tempfile.mkdtemp(prefix="arm_")
    names, codes = [], []
    with open(os.path.join(there, "cases"), "wb") as f:
        for name, hw, fp, base, index in cases(rng, o.n):
            names.append(name); codes.append(hw)
            f.write(struct.pack("<24H4BI", *code([h & 0xFFFF for h in hw]), fp, base, index, 0, rng.getrandbits(32) | 1))
    wsl = lambda path: "/mnt/" + path[0].lower() + path[2:].replace("\\", "/")
    # (QEMU does not run a program that lies on a Windows disk, and wants it away from address 0)
    script = """T=$(mktemp -d); cd "%s"
arm-none-eabi-gcc -march=armv7ve+simd -mfpu=neon-vfpv4 -mfloat-abi=hard -mthumb -O1 -ffreestanding -nostdlib -static -Wl,-Ttext-segment=0x100000,-z,max-page-size=4096 arm_run.c -o $T/arm -lgcc || exit 1
x86_64-w64-mingw32-gcc -march=x86-64-v2 -funsigned-char -fno-strict-aliasing -fwrapv -std=gnu11 -O2 -static -I../win arm_run.c ../win/arm.c -o "%s/host.exe" || exit 1
cd $T; cp "%s/cases" .; qemu-arm ./arm cases out; echo "QEMU: $?"; cp out "%s/qemu"; cd /; rm -r $T
""" % ((wsl(HERE),) + (wsl(there),) * 3)
    with open(os.path.join(there, "go.sh"), "w", newline="\n") as f: f.write(script)
    r = subprocess.run(["wsl.exe", "-d", "Ubuntu", "--", "bash", wsl(there) + "/go.sh"], capture_output=True, text=True)
    print((r.stdout + r.stderr).strip())
    if r.returncode or not os.path.exists(os.path.join(there, "qemu")): sys.exit("QEMU did not run")
    want = open(os.path.join(there, "qemu"), "rb").read(); size, wrong = struct.calcsize("<16I16Q2I"), 0
    if len(want) != len(names) * 8 * size: sys.exit("QEMU stopped at case %d (%s): %s" % (len(want) // size // 8, names[min(len(names) - 1, len(want) // size // 8)], len(want)))
    for how in ("plain", "loose", "own"):
        r = subprocess.run([os.path.join(there, "host.exe"), os.path.join(there, "cases"), os.path.join(there, how), how], capture_output=True, text=True)
        print("%s: %s" % (how, r.stdout.strip().replace("\n", "; ")))
        got, bad, shown = open(os.path.join(there, how), "rb").read(), collections.Counter(), collections.Counter()
        if len(got) != len(want): sys.exit("%s: stopped (%d)" % (how, r.returncode))
        for i in range(0, len(want), size):
            if got[i:i + size] == want[i:i + size]: continue
            k = i // size // 8; bad[names[k]] += 1
            if shown[names[k]] < 2 and len(shown) < 30:
                shown[names[k]] += 1; g, w = struct.unpack_from("<16I16Q2I", got, i), struct.unpack_from("<16I16Q2I", want, i)
                print("   %s, %s (run %d): %s" % (names[k], " ".join("%04X" % (h & 0xFFFF) for h in codes[k]), i // size % 8, ", ".join("%s %X, QEMU %X" % (NAMES[j], g[j], w[j]) for j in range(34) if g[j] != w[j])))
        print("%s: %d kinds, %d instructions, %d runs, %d wrong %s" % (how, len(set(names)), len(names), len(names) * 8, sum(bad.values()), dict(bad) if bad else "")); wrong += sum(bad.values())
    if o.keep: print(there)
    else: shutil.rmtree(there, ignore_errors=True)
    sys.exit(wrong != 0)


if __name__ == "__main__": main()
