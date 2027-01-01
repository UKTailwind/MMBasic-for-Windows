#!/usr/bin/env python3
"""arm.py: what the CMM2's programs say to its chip, made to work on Windows as they are compiled (build.py), their sources as they stand.
It is given each file after the C preprocessor:
  - a register's address that is made a pointer, (*(volatile uint32_t *)0x50001044), becomes the same address given by cmm2_hw(), a call of MMBasic for
    Windows' own (win/hw.c): it does what the last writes ask of the chip, and brings the register up to date before the program looks at it;
  - ARM instructions in asm statements become C. One that it does not know stops the build, with its text.
arm.py file.i shows what it makes of a file.   MIT License, as cmm2img.h."""
import bisect, os, platform, re, sys
# the chip's registers: APB1, APB2, AHB1; AHB2; the display, the DMA2D and the rest of AXI; AHB4 and APB4 (GPIO, RCC); the processor's own
HW = ((0x40000000, 0x40040000), (0x48020000, 0x48023000), (0x50000000, 0x53010000), (0x58000000, 0x58027000), (0x5C000000, 0x5C010000), (0xE0000000, 0xE0100000))
ishw = lambda v: any(a <= v < b for a, b in HW)
STR = r'(?:"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\')'
NUMBER = r"(?:0[xX][0-9A-Fa-f]+|\d+)[uUlL]*"
class Unknown(Exception): pass

# ---- registers ----
CAST = re.compile(STR + r"|(\*\s*(?:(?:const|volatile|__volatile__|restrict)\s*)*\)\s*)((?:\(\s*)*)(" + NUMBER + r")")
def constant(s, i):                             # a whole expression of numbers from i on, in brackets or not: its value and end
    if s[i] == "(":
        d = 0
        for j in range(i, min(len(s), i + 200)):
            d += (s[j] == "(") - (s[j] == ")")
            if not d: break
        t = s[i:j + 1]
    else: t = re.compile(NUMBER).match(s, i).group(); j = i + len(t) - 1
    u = re.sub(r"\(\s*(?:const\s+|volatile\s+)*(?:unsigned|signed|long|int|uint32_t|uintptr_t|size_t)(?:\s+(?:long|int|unsigned))*\s*\)", " ", t)
    u = re.sub(r"\b(0[xX][0-9A-Fa-f]+|\d+)[uUlL]+", r"\1", u)
    if not re.fullmatch(r"[\s0-9A-Fa-fxX()+*<|-]+", u): return None
    try: return int(eval(re.sub(r"\b0(?=\d)", "0o", u), {"__builtins__": {}})) & 0xFFFFFFFF, j + 1
    except Exception: return None
def registers(s):
    o, at, n = [], 0, 0
    for m in CAST.finditer(s):
        if m.start() < at or m[1] is None: continue
        i = m.end(1); c = constant(s, i)
        if c and ishw(c[0]): o += [s[at:i], "cmm2_hw(0x%Xu)" % c[0]]; at = c[1]; n += 1
        elif not c:
            v = int(re.match(r"0[xX][0-9A-Fa-f]+|\d+", m[3])[0], 0) if not re.match(r"0\d", m[3]) else 0
            if ishw(v): o += [s[at:m.start(3)], "cmm2_hw(0x%Xu)" % v]; at = m.end(3); n += 1        # (a base with something added)
    return ("".join(o) + s[at:], n) if n else (s, 0)

# ---- asm statements ----
ASM = re.compile(STR + r"|\b(__asm__|__asm|asm)\b((?:\s*(?:__volatile__|volatile|__inline__|inline|goto)\b)*)\s*\(")
def close(s, i):                                # the bracket that closes the one at i
    d = 0; r = re.compile(STR + r"|[()]")
    for m in r.finditer(s, i):
        if m[0] == "(": d += 1
        elif m[0] == ")":
            d -= 1
            if not d: return m.start()
    raise Unknown("a bracket is not closed")
def split(t, c):                                # at c, outside strings and brackets
    o, d, at = [], 0, 0
    for m in re.finditer(STR + r"|[()\[\]{}]|" + re.escape(c), t):
        if m[0] in "([{": d += 1
        elif m[0] in ")]}": d -= 1
        elif m[0] == c and not d: o.append(t[at:m.start()]); at = m.end()
    return o + [t[at:]]
def text(t):
    p = re.findall(r'"((?:[^"\\]|\\.)*)"', t)
    return "".join(p).replace("\\n", "\n").replace("\\t", " ").replace('\\"', '"').replace("\\\\", "\\")
def operands(t):                                # [name] "constraint" (expression)
    o = []
    for p in split(t, ","):
        if not p.strip(): continue
        m = re.match(r'\s*(?:#[^\n]*\n\s*)*(?:\[\s*(\w+)\s*\])?\s*((?:"[^"]*"\s*)+)\(', p)
        if not m: raise Unknown("operand " + p.strip())
        j = close(p, m.end() - 1); o.append([m[1], text(m[2]), p[m.end():j].strip()])
    return o
REGS = re.compile(r"r\d\d?|sp|lr|pc|ip|fp|sl|sb|[sdq]\d\d?")

U, S, UL, SL = "unsigned int", "int", "unsigned long long", "long long"
HELP = """
static __inline__ __attribute__((unused)) unsigned arm_ror(unsigned v, unsigned n) { n &= 31; return n ? v >> n | v << (32 - n) : v; }
static __inline__ __attribute__((unused)) unsigned arm_lsl(unsigned v, unsigned n) { n &= 255; return n > 31 ? 0 : v << n; }
static __inline__ __attribute__((unused)) unsigned arm_lsr(unsigned v, unsigned n) { n &= 255; return n > 31 ? 0 : v >> n; }
static __inline__ __attribute__((unused)) unsigned arm_asr(unsigned v, unsigned n) { n &= 255; return (unsigned)((int)v >> (n > 31 ? 31 : n)); }
static __inline__ __attribute__((unused)) unsigned arm_rbit(unsigned v) { unsigned r = 0; int i; for (i = 0; i < 32; i++) r |= (v >> i & 1) << (31 - i); return r; }
static __inline__ __attribute__((unused)) unsigned arm_clz(unsigned v) { return v ? (unsigned)__builtin_clz(v) : 32; }
static __inline__ __attribute__((unused)) unsigned arm_ssat(long long v, int n) { long long m = (1LL << (n - 1)) - 1; return (unsigned)(v > m ? m : v < -m - 1 ? -m - 1 : v); }
static __inline__ __attribute__((unused)) unsigned arm_usat(long long v, int n) { long long m = (1LL << n) - 1; return (unsigned)(v > m ? m : v < 0 ? 0 : v); }
static __inline__ __attribute__((unused)) unsigned arm_two(unsigned a, unsigned b) { return (a & 0xFFFF) | b << 16; }
static __inline__ __attribute__((unused)) int arm_lo(unsigned v) { return (short)v; }
static __inline__ __attribute__((unused)) int arm_hi(unsigned v) { return (int)v >> 16; }
static __inline__ __attribute__((unused)) unsigned arm_bytes(unsigned a, unsigned b, int op) { unsigned r = 0; int i; for (i = 0; i < 32; i += 8) { int x = a >> i & 255, y = b >> i & 255, v = op == 0 ? x + y : op == 1 ? x - y : op == 2 ? (x + y > 255 ? 255 : x + y) : op == 3 ? (x < y ? 0 : x - y) : (x + y) >> 1; r |= (unsigned)(v & 255) << i; } return r; }
"""
def shifted(v, sh):                             # Rm, lsl #n
    if sh is None: return v
    m = re.fullmatch(r"(lsl|lsr|asr|ror)\s*#?\s*(.+)", sh.strip(), re.I)
    if not m: raise Unknown("shift " + sh)
    return "arm_%s(%s, %s)" % (m[1].lower(), v, m[2])
class Body:
    """One asm statement's instructions as C: each operand a variable of its own, and the registers it names itself"""
    def __init__(s, ops, val): s.ops, s.val, s.regs, s.out = ops, val, set(), []
    def r(s, t):                                # what is read
        t = t.strip()
        if t.startswith("#"): t = t[1:].strip()
        if re.fullmatch(r"-?" + NUMBER, t): return "(unsigned)" + (t if t[0] != "-" else "(%s)" % t)
        return s.w(t)
    def w(s, t):                                # what is written
        t = t.strip()
        if t in s.ops: return t
        t = {"ip": "r12", "fp": "r11", "sl": "r10", "sb": "r9", "lr": "r14"}.get(t.lower(), t.lower())
        if re.fullmatch(r"r\d\d?", t): s.regs.add(t); return "arm_" + t
        raise Unknown("register " + t)
    def line(s, l):
        m = re.match(r"([a-z]\w*)(?:\.[nw])?\s*(.*)$", l, re.I)
        if not m: raise Unknown(l)
        op, a = m[1].lower(), [x.strip() for x in split(m[2], ",")] if m[2].strip() else []; r, w = s.r, s.w; o = s.out.append
        if op in ("nop", "dsb", "isb", "dmb", "wfi", "wfe", "sev", "pld", "yield", "clrex", "it"):
            if op == "it": raise Unknown(l)
            o("__asm__ __volatile__(\"\" ::: \"memory\");" if op in ("dsb", "isb", "dmb") else ";"); return
        if op in ("cpsid", "cpsie"): o("cmm2_irqs_off(%d);" % (op == "cpsid") if "i" in l.split(None, 1)[1] else ";"); return
        if op == "bkpt" or op == "udf": o("__builtin_trap();"); return
        if op == "mrs":                         # (the stack pointers: this routine's own; no limit)
            n = a[1].lower()
            if n in ("psp", "msp"): o("%s = (unsigned)(unsigned long long)__builtin_frame_address(0);" % w(a[0])); return
            if n == "primask": o("%s = cmm2_irqs_off(2);" % w(a[0])); return
            if n in ("psplim", "msplim", "basepri", "faultmask", "control", "ipsr", "apsr", "xpsr"): o("%s = 0;" % w(a[0])); return
            raise Unknown(l)
        if op == "msr" and a[0].lower() == "primask": o("cmm2_irqs_off(%s & 1);" % r(a[1])); return
        if op == "msr" and a[0].lower() in ("basepri", "faultmask", "basepri_max"): o(";"); return
        f2 = {"mov": "%s", "movs": "%s", "movw": "%s", "mvn": "~%s", "mvns": "~%s", "neg": "0u - %s", "negs": "0u - %s", "uxtb": "%s & 255u", "uxth": "%s & 0xFFFFu", "sxtb": "(unsigned)(int)(signed char)%s",
              "sxth": "(unsigned)(int)(short)%s", "rev": "__builtin_bswap32(%s)", "rbit": "arm_rbit(%s)", "clz": "arm_clz(%s)", "rev16": "((%s & 0xFF00FFu) << 8 | (%s >> 8 & 0xFF00FFu))",
              "revsh": "(unsigned)(int)(short)__builtin_bswap16((unsigned short)%s)", "uxtb16": "%s & 0xFF00FFu", "sxtb16": "arm_two((unsigned)(int)(signed char)%s, (unsigned)(int)(signed char)(%s >> 16))"}
        if op in ("mov", "movs") and len(a) > 1 and a[1].lower() == "sp": o("%s = (unsigned)(unsigned long long)__builtin_frame_address(0);" % w(a[0])); return
        if op in f2 and len(a) in (2, 3):
            v = shifted(r(a[1]), a[2] if len(a) > 2 else None); o("%s = %s;" % (w(a[0]), f2[op].replace("%s", "(" + v + ")"))); return
        if op == "movt": o("%s = (%s & 0xFFFFu) | %s << 16;" % (w(a[0]), w(a[0]), r(a[1]))); return
        f3 = {"add": "%s + %s", "sub": "%s - %s", "rsb": "%2 - %1", "and": "%s & %s", "orr": "%s | %s", "eor": "%s ^ %s", "bic": "%s & ~%s", "orn": "%s | ~%s", "mul": "%s * %s"}
        b = op[:-1] if op.endswith("s") and op[:-1] in f3 else op
        if b in f3 and len(a) >= 2:
            if len(a) == 2 or (len(a) == 3 and re.match(r"(lsl|lsr|asr|ror)\b", a[2], re.I)): a = [a[0]] + a
            x, y = "(%s)" % r(a[1]), "(%s)" % shifted(r(a[2]), a[3] if len(a) > 3 else None)
            o("%s = %s;" % (w(a[0]), f3[b].replace("%1", x).replace("%2", y) if "%1" in f3[b] else f3[b] % (x, y))); return
        b = op[:-1] if op.endswith("s") else op
        if b in ("lsl", "lsr", "asr", "ror"):
            if len(a) == 2: a = [a[0]] + a
            o("%s = arm_%s(%s, %s);" % (w(a[0]), b, r(a[1]), r(a[2]))); return
        n = [r(x) for x in a[1:4]] if len(a) >= 3 and not re.match(r"[lar]s[lr]\b|ror\b", a[2], re.I) and "[" not in l and "{" not in l and op not in ("umull", "smull", "umlal", "smlal", "umaal", "smlald", "smlalbb") and all(not re.match(r"[lar]s[lr]\b|ror\b", x, re.I) for x in a[1:4]) else None
        f = {"mla": "%s * %s + %s", "mls": "%3 - %1 * %2", "udiv": "%2 ? %1 / %2 : 0", "sdiv": "%2 ? (unsigned)((int)%1 / (int)%2) : 0",
             "smulbb": "(unsigned)(arm_lo(%s) * arm_lo(%s))", "smulbt": "(unsigned)(arm_lo(%s) * arm_hi(%s))", "smultb": "(unsigned)(arm_hi(%s) * arm_lo(%s))", "smultt": "(unsigned)(arm_hi(%s) * arm_hi(%s))",
             "smlabb": "(unsigned)(arm_lo(%s) * arm_lo(%s)) + %s", "smlabt": "(unsigned)(arm_lo(%s) * arm_hi(%s)) + %s", "smlatb": "(unsigned)(arm_hi(%s) * arm_lo(%s)) + %s", "smlatt": "(unsigned)(arm_hi(%s) * arm_hi(%s)) + %s",
             "smulwb": "(unsigned)((long long)(int)%s * arm_lo(%s) >> 16)", "smulwt": "(unsigned)((long long)(int)%s * arm_hi(%s) >> 16)",
             "smlawb": "(unsigned)((long long)(int)%s * arm_lo(%s) >> 16) + %s", "smlawt": "(unsigned)((long long)(int)%s * arm_hi(%s) >> 16) + %s",
             "smmul": "(unsigned)((long long)(int)%s * (int)%s >> 32)", "smmla": "(unsigned)((long long)(int)%s * (int)%s >> 32) + %s", "smmulr": "(unsigned)(((long long)(int)%s * (int)%s + 0x80000000LL) >> 32)",
             "smuad": "(unsigned)arm_lo(%1) * arm_lo(%2) + (unsigned)arm_hi(%1) * arm_hi(%2)", "smlad": "(unsigned)arm_lo(%1) * arm_lo(%2) + (unsigned)arm_hi(%1) * arm_hi(%2) + %3",
             "smusd": "(unsigned)arm_lo(%1) * arm_lo(%2) - (unsigned)arm_hi(%1) * arm_hi(%2)", "smuadx": "(unsigned)arm_lo(%1) * arm_hi(%2) + (unsigned)arm_hi(%1) * arm_lo(%2)",
             "smladx": "(unsigned)arm_lo(%1) * arm_hi(%2) + (unsigned)arm_hi(%1) * arm_lo(%2) + %3",
             "qadd": "arm_ssat((long long)(int)%s + (int)%s, 32)", "qsub": "arm_ssat((long long)(int)%s - (int)%s, 32)",
             "qadd16": "arm_two(arm_ssat(arm_lo(%1) + arm_lo(%2), 16), arm_ssat(arm_hi(%1) + arm_hi(%2), 16))", "qsub16": "arm_two(arm_ssat(arm_lo(%1) - arm_lo(%2), 16), arm_ssat(arm_hi(%1) - arm_hi(%2), 16))",
             "sadd16": "arm_two(%1 + %2, (%1 >> 16) + (%2 >> 16))", "uadd16": "arm_two(%1 + %2, (%1 >> 16) + (%2 >> 16))", "ssub16": "arm_two(%1 - %2, (%1 >> 16) - (%2 >> 16))", "usub16": "arm_two(%1 - %2, (%1 >> 16) - (%2 >> 16))",
             "shadd16": "arm_two((unsigned)((arm_lo(%1) + arm_lo(%2)) >> 1), (unsigned)((arm_hi(%1) + arm_hi(%2)) >> 1))", "uhadd16": "arm_two(((%1 & 0xFFFFu) + (%2 & 0xFFFFu)) >> 1, ((%1 >> 16) + (%2 >> 16)) >> 1)",
             "uadd8": "arm_bytes(%1, %2, 0)", "usub8": "arm_bytes(%1, %2, 1)", "uqadd8": "arm_bytes(%1, %2, 2)", "uqsub8": "arm_bytes(%1, %2, 3)", "uhadd8": "arm_bytes(%1, %2, 4)",
             "ubfx": "%1 >> %2 & (unsigned)((1ULL << %3) - 1)", "sbfx": "(unsigned)((int)(%1 << (32 - %2 - %3)) >> (32 - %3))"}
        if op in f and n and len(n) >= 2:
            t = f[op]; n = ["(%s)" % x for x in n]
            if "%s" in t: t = t % tuple(n[:t.count("%s")])
            else:
                for k, x in enumerate(n): t = t.replace("%%%d" % (k + 1), x)
            o("%s = %s;" % (w(a[0]), t)); return
        if op in ("pkhbt", "pkhtb") and len(a) in (3, 4):
            x, y = "(%s)" % r(a[1]), "(%s)" % shifted(r(a[2]), a[3] if len(a) > 3 else None)
            o("%s = %s;" % (w(a[0]), "(%s & 0xFFFFu) | (%s & 0xFFFF0000u)" % ((x, y) if op == "pkhbt" else (y, x)))); return
        if op in ("ssat", "usat"): o("%s = arm_%s((int)%s, %s);" % (w(a[0]), op, "(%s)" % shifted(r(a[2]), a[3] if len(a) > 3 else None), a[1].lstrip("#"))); return
        if op in ("ssat16", "usat16"): k = a[1].lstrip("#"); v = r(a[2]); o("%s = arm_two(arm_%s(arm_lo(%s), %s), arm_%s(arm_hi(%s), %s));" % (w(a[0]), op[:4], v, k, op[:4], v, k)); return
        if op == "bfi": k = "((unsigned)((1ULL << %s) - 1) << %s)" % (a[3].lstrip("#"), a[2].lstrip("#")); o("%s = (%s & ~%s) | (%s << %s & %s);" % (w(a[0]), w(a[0]), k, r(a[1]), a[2].lstrip("#"), k)); return
        if op == "bfc": o("%s &= ~((unsigned)((1ULL << %s) - 1) << %s);" % (w(a[0]), a[2].lstrip("#"), a[1].lstrip("#"))); return
        if op in ("umull", "smull", "umlal", "smlal", "umaal"):
            lo, hi, x, y = w(a[0]), w(a[1]), r(a[2]), r(a[3]); p = "(unsigned long long)%s * %s" % (x, y) if op[0] == "u" else "(unsigned long long)((long long)(int)%s * (int)%s)" % (x, y)
            if op.endswith("lal"): p = "((unsigned long long)%s << 32 | %s) + %s" % (hi, lo, p)
            if op == "umaal": p = "(unsigned long long)%s * %s + %s + %s" % (x, y, lo, hi)
            o("{ unsigned long long arm_v = %s; %s = (unsigned)arm_v; %s = (unsigned)(arm_v >> 32); }" % (p, lo, hi)); return
        m = re.fullmatch(r"(ldr|str)(b|h|sb|sh|)", op)
        if m and len(a) >= 2 and a[1].startswith("["):
            t = ", ".join(a[1:]); k = re.fullmatch(r"\[\s*([^,\]]+?)\s*(?:,\s*([^,\]]+?)\s*(?:,\s*([^\]]+?))?)?\s*\](!)?(?:\s*,\s*(.+))?", t)
            if not k: raise Unknown(l)
            ty = {"": "unsigned", "b": "unsigned char", "h": "unsigned short", "sb": "signed char", "sh": "short"}[m[2]]; base = w(k[1]); ad = base
            if k[2]: ad = "(%s + %s)" % (base, shifted(r(k[2]), k[3]))
            if k[4]: o("%s = %s;" % (base, ad)); ad = base
            p = "*(volatile %s *)(unsigned long long)%s" % (ty, ad)
            o("%s = (unsigned)(int)%s;" % (w(a[0]), p) if m[1] == "ldr" and ty[0] == "s" else "%s = %s;" % (w(a[0]), p) if m[1] == "ldr" else "%s = (%s)%s;" % (p, ty, w(a[0])))
            if k[5]: o("%s += %s;" % (base, r(k[5])))
            return
        raise Unknown(l)
    def code(s): return ("unsigned %s; " % ", ".join("arm_%s = 0" % x for x in sorted(s.regs)) if s.regs else "") + " ".join(s.out)
X86 = re.compile(r"\b(?:xor|not|or|sar|shl|shr|test|lea|sbb|adc[lq]|cpuid|rdtsc|pause|lock|cmpxchg|movd|bswap|mov[lq]|mul[lq]|add[lq]|xgetbv|bs[rf][lq]?|cld|stosd?|fnstcw|fldcw|ldmxcsr|stmxcsr)\b|%%")
A64 = re.compile(r"\b[xw](?:[0-9]|[12][0-9]|30|zr)\b|%[xw](?:\d|\[)|\bv\d+\.\d*[bhsd]\b|\b(?:mrs|msr)\s+\S*_EL0\b", re.I) if (os.environ.get("MMB_ARCH") or platform.machine()) == "aarch64" else None      # a 64-bit ARM's own, for the Raspberry Pi: no CMM2 has such registers
def statement(t):
    """an asm statement's text in its brackets: C, or None to leave it as it is"""
    p = split(t.replace("::", ": :"), ":"); code = text(p[0]); code = re.sub(r"/\*.*?\*/|(?:@|//)[^\n]*", "", code)
    lines = [l.strip() for l in re.split(r"[;\n]", code) if l.strip()]
    if not lines or X86.search(code) and not A64 or A64 and A64.search(code): return None               # (a barrier for the compiler; or a PC's instructions already)
    outs = operands(p[1]) if len(p) > 1 else []; ins = operands(p[2]) if len(p) > 2 else []
    names, decl, after = {}, [], []; allops = outs + ins
    for k, (n, c, e) in enumerate(allops):
        v = "arm_o%d" % k; out = k < len(outs); wide = "%Q" in code or "%R" in code
        if out:
            decl.append("unsigned %s = %s, %s_h = %s; (void)%s_h;" % ((v, "(unsigned)(unsigned long long)(%s)" % e, v, "(unsigned)((unsigned long long)(unsigned long long)(%s) >> 32)" % e, v) if c.startswith("+") else (v, "0", v, "0", v)))
            after.append("%s = (__typeof__(%s))%s;" % (e, e, "(sizeof(%s) == 8 ? (unsigned long long)%s_h << 32 | %s : %s)" % (e, v, v, v) if wide else v))
        else:
            m = re.fullmatch(r"\s*(\d+)\s*", c)
            decl.append("unsigned %s = (unsigned)(unsigned long long)(%s), %s_h = (unsigned)((unsigned long long)(unsigned long long)(%s) >> 32); (void)%s; (void)%s_h;" % (v, e, v, e, v, v))
            if m: decl.append("arm_o%s = %s;" % (m[1], v))
        names[str(k)] = v
        if n: names[n] = v
    def sub(m):
        n = m[2] or m[3]
        if n not in names: raise Unknown("operand %" + n)
        return names[n] + ("_h" if m[1] in ("R", "H") else "")
    b = Body(set(names.values()) | {v + "_h" for v in names.values()}, names)
    for l in lines:
        l = re.sub(r"%([QRHwcax])?(?:\[(\w+)\]|(\d))", sub, l)
        l = re.sub(r"#\s*(arm_o\d+)", r"\1", l)
        b.line(l)
    return "do { %s %s %s } while (0)" % (" ".join(decl), b.code(), " ".join(after))
def inside(s, at):
    """in a routine's body? (namespaces and extern "C" are not one)"""
    d = []; r = re.compile(STR + r"|[{};]"); was = 0
    for m in r.finditer(s, 0, at):
        if m[0] == "{": d.append(not re.search(r'(?:\bnamespace\b[^;{}()]*|\bextern\s*"C"\s*)$', s[max(was, m.start() - 200):m.start()])); was = m.end()
        elif m[0] == "}": d and d.pop(); was = m.end()
        elif m[0] == ";": was = m.end()
    return any(d)
NAKED = re.compile(r"__attribute__\s*\(\(\s*(?:__)?naked(?:__)?\s*\)\)")
def naked(s):
    """a routine of ARM instructions alone (a fault's handler): Windows has its own way with faults, so it only stops the program"""
    o, at = [], 0
    for m in NAKED.finditer(s):
        if m.start() < at: continue
        k = re.compile(r"[;{]").search(s, m.end())
        if not k or k[0] == ";": o += [s[at:m.start()]]; at = m.end(); continue
        d = 0
        for b in re.compile(STR + r"|[{}]").finditer(s, k.start()):
            if b[0] == "{": d += 1
            elif b[0] == "}":
                d -= 1
                if not d: break
        o += [s[at:m.start()], s[m.end():k.start()], "{ __builtin_trap(); }"]; at = b.end()
    return "".join(o) + s[at:]
def assembler(s):
    o, at, n, bad = [], 0, 0, []; marks = [(m.start(), m.end(), m[2], int(m[1])) for m in re.finditer(r'^# (\d+) "([^"]*)"[^\n]*$', s, re.M)]; starts = [m[0] for m in marks]
    for m in ASM.finditer(s):
        if m.start() < at or m[1] is None: continue
        i = m.end() - 1; k = bisect.bisect(starts, m.start()) - 1; mark = marks[k] if k >= 0 else None
        if mark and mark[2].startswith("/usr/"): continue       # (the compiler's own headers)
        try:
            j = close(s, i); t = s[i + 1:j]; was = s[max(0, m.start() - 80):m.start()].rstrip()
            if not m[2].strip() and was[-1:] not in ("", ";", "{", "}", ")", ":") or (was[-1:] == ")" and re.match(r"\s*(?:;|,|__attribute__|=)", s[j + 1:j + 20]) and re.fullmatch(r'\s*"[\w.$]+"\s*', t) and not re.fullmatch(r'\s*"(?:nop|dsb|isb|dmb|wfi|wfe|sev)"\s*', t)):
                k = text(t).strip()             # a name for the linker, or a variable kept in a register: that is let go
                if REGS.fullmatch(k.lower()): o += [s[at:m.start()]]; at = j + 1; n += 1
                continue
            c = statement(t)
            if c is None: continue
            o += [s[at:m.start()], c]; at = j + 1; n += 1
        except Unknown as e:
            why = "ARM code that arm.py does not know: %s   in   %s" % (e, " ".join(s[m.start():min(len(s), i + 200)].split())[:200])
            if inside(s, m.start()):            # a statement: an error only if the compiler keeps it (a header may have what nobody calls)
                try: j = close(s, i)
                except Unknown: j = None
                if j:
                    o += [s[at:m.start()], "do { extern void arm_unknown%d(void) __attribute__((error(\"%s\"))); arm_unknown%d(); } while (0)" % (n, re.sub(r'[\\"]', "'", why), n)]; at = j + 1; n += 1; continue
            where = "%s:%d" % (mark[2], mark[3] + s.count("\n", mark[1] + 1, m.start())) if mark else "?"
            bad.append("%s: error: ARM code that arm.py does not know: %s   in   %s" % (where, e, " ".join(s[m.start():min(len(s), i + 260)].split())[:260]))
    return "".join(o) + s[at:], n, bad
def translate(s, cxx=False):
    """the file, what is wrong with it"""
    n = k = 0; bad = []
    if re.search(r"0[xX](?:4|5|[eE]0)[0-9A-Fa-f]{6,}|\b\d{10}", s): s, n = registers(s)
    if NAKED.search(s): s = naked(s)
    if ASM.search(s): s, k, bad = assembler(s)
    if "cmm2_irqs_off(" in s: s = ('extern "C" ' if cxx else "extern ") + "unsigned cmm2_irqs_off(unsigned);\n" + s
    if n: s = ('extern "C" ' if cxx else "extern ") + "unsigned cmm2_hw(unsigned);\n" + s
    if k: s = '# 1 "<arm.py>" 3\n' + HELP + s
    return s, bad
if __name__ == "__main__":
    t, b = translate(open(sys.argv[1], encoding="latin-1").read()); sys.stdout.write(t); sys.stderr.write("\n".join(b) + "\n" if b else "")
