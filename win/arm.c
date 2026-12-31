/* arm.c: an interpreter for the machine code in a CSUB: ARMv7E-M, Thumb and Thumb-2 with the DSP instructions, and the FPU with doubles and singles (FPv5), as the
   Cortex-M7 of a CMM2 runs it. No cycle is counted. The addresses are the CMM2's and Windows' alike: all of MMBasic's memory is below 4 GB (os.c), so a load is a load.

   The code is made ready once (ArmReady): an ArmI for each halfword, whether an instruction starts there or not, as data lies between the routines. An IT makes its
   next instructions conditional only when it is run: a constant that looks like an IT (-0.2 ends in BFC9) must do nothing to what follows. So its instructions are
   made ready twice: as they are, and with their conditions, in a place of their own that the IT goes to.
   Code that is not a CSUB's own (copied to CFuncRam or the heap) is made ready a few instructions at a time, and nothing of it kept.

   What is not here gives ARM_UNKNOWN. Not done: half-precision numbers, the FPU's other rounding modes, its exception flags. test/arm.py compares all of it with QEMU. */
#include <string.h>
#include <math.h>
#ifndef __aarch64__
#include <immintrin.h>
#endif
#include "arm.h"

#define OPS(X) X(UND) X(COND) X(NOP) X(RARE) X(IT) X(GOTO) X(END) \
 X(MOVI) X(MOVSI) X(MOVR) X(MOVSR) X(MOVSP) X(ADDI) X(ADDSP) X(ADDSI) X(SUBSI) X(CMPI) X(ADDR_) X(ADDRSP) X(ADDSR) X(SUBSR) X(CMPR) X(LSLSI) X(LSRSI) X(ASRSI) \
 X(ANDS) X(EORS) X(LSLS) X(LSRS) X(ASRS) X(ADCS) X(SBCS) X(RORS) X(TST) X(RSBS) X(CMN) X(ORRS) X(MULS) X(BICS) X(MVNS) \
 X(DPI) X(DPR) X(SHR) X(MUL) X(MLA) X(MLS) X(UMULL) X(SMULL) X(UMLAL) X(SMLAL) X(SDIV) X(UDIV) X(UBFX) X(SBFX) X(BFI) X(BFC) X(MOVT) X(CLZ) X(RBIT) \
 X(SXTH) X(SXTB) X(UXTH) X(UXTB) X(REV) X(REV16) X(REVSH) \
 X(LDR) X(LDRB) X(LDRH) X(LDRSB) X(LDRSH) X(STR) X(STRB) X(STRH) X(LDRX) X(LDRBX) X(LDRHX) X(LDRSBX) X(LDRSHX) X(STRX) X(STRBX) X(STRHX) \
 X(LDRL) X(LDRP) X(LDRD) X(LDRDL) X(STRD) X(LDM) X(STM) X(PUSH) X(POP) \
 X(B) X(BFAR) X(BEQ) X(BNE) X(BCS) X(BCC) X(BMI) X(BPL) X(BVS) X(BVC) X(BHI) X(BLS) X(BGE) X(BLT) X(BGT) X(BLE) X(BL) X(BLFAR) X(BX) X(BLX) X(MOVPC) X(ADDPC) \
 X(CBZ) X(CBNZ) X(CBFAR) X(TBB) \
 X(VLDR) X(VSTR) X(VLDRL) X(VLDRS) X(VSTRS) X(VLDRSL) X(VLDM) X(VSTM) X(VMOV) X(VMOVS) X(VMOVI) X(VMOVIS) X(VMRS) X(VMOVRRD) X(VMOVDRR) X(VMOVRS) X(VMOVSR) \
 X(VADD) X(VSUB) X(VMUL) X(VNMUL) X(VDIV) X(VMLA) X(VFMA) X(VNEG) X(VABS) X(VSQRT) X(VCMP) X(VCMPZ) \
 X(VCVTDI) X(VCVTDU) X(VCVTID) X(VCVTUD) X(VCVTSD) X(VCVTDS) X(FS)
enum {
#define X(a) O_##a,
OPS(X)
#undef X
    O_COUNT
};
_Static_assert(O_COUNT <= 256, "an operation's number is a byte");

/* ---- numbers ---- */
static uint32_t Ror(uint32_t v, int n) { n &= 31; return n ? v >> n | v << (32 - n) : v; }
static uint32_t Expand(uint32_t i, int *carry) {        /* Thumb-2's 12-bit constants. carry -1: as it was */
    uint32_t b = i & 255;
    *carry = -1;
    if(!(i >> 10)) switch(i >> 8 & 3) { case 0: return b; case 1: return b | b << 16; case 2: return b << 8 | b << 24; default: return b * 0x01010101u; }
    uint32_t v = Ror(0x80 | (i & 127), i >> 7);
    *carry = v >> 31;
    return v;
}
static uint64_t FpConst(int i) { return (uint64_t)(i >> 7 & 1) << 63 | (i >> 6 & 1 ? 0x3FCull : 0x400ull) << 52 | (uint64_t)(i & 63) << 48; }
static uint32_t FpConstS(int i) { return (uint32_t)(i >> 7 & 1) << 31 | (i >> 6 & 1 ? 0x7Cu : 0x80u) << 23 | (uint32_t)(i & 63) << 19; }

/* ---- the code made ready ---- */
static void Branch(ArmI *p, const ArmCode *b, int inside, int outside, uint32_t to) {
    if(to - b->base < b->size) { p->op = inside; p->i = (to - b->base) >> 1; } else { p->op = outside; p->i = to; }
}
static int One32(ArmI *p, const ArmCode *b, uint32_t pc, uint32_t w, uint32_t l);
/* the instruction at pc. it: inside an IT, where the short ones leave the flags alone. How many halfwords it has */
static int One(ArmI *p, const ArmCode *b, uint32_t pc, int it) {
    const uint16_t *h = (const uint16_t *)(uintptr_t)pc; uint32_t w = h[0];
    int d = w & 7, n = w >> 3 & 7, m = w >> 6 & 7, i5 = w >> 6 & 31, r8 = w >> 8 & 7, i8 = w & 255;
#define S(o, D, N, M, V) do { p->op = O_##o; p->d = (D); p->n = (N); p->m = (M); p->i = (uint32_t)(V); } while(0)
    memset(p, 0, sizeof(*p)); p->op = O_UND; p->len = 1; p->pc = pc; p->i = w;
    if(w >= 0xE800) { p->len = 2; return One32(p, b, pc, w, h[1]); }
    switch(w >> 11) {
        case 0: if(i5) { if(it) S(SHR, d, n, 0, i5); else S(LSLSI, d, n, 0, i5); } else if(it) S(MOVR, d, n, 0, 0); else S(MOVSR, d, n, 0, 0); break;
        case 1: case 2:
            if(it || !i5) { S(SHR, d, n, w >> 11, i5 ? i5 : 32); p->x = !it; }
            else if(w >> 11 == 1) S(LSRSI, d, n, 0, i5); else S(ASRSI, d, n, 0, i5);
            break;
        case 3: {
            int sub = w >> 9 & 1;
            if(w >> 10 & 1) { if(it) S(ADDI, d, n, 0, sub ? -m : m); else if(sub) S(SUBSI, d, n, 0, m); else S(ADDSI, d, n, 0, m); }
            else if(it) { S(DPR, d, n, m, 0); p->x = sub ? 13 : 8; } else if(sub) S(SUBSR, d, n, m, 0); else S(ADDSR, d, n, m, 0);
            break;
        }
        case 4: if(it) S(MOVI, r8, 0, 0, i8); else S(MOVSI, r8, 0, 0, i8); break;
        case 5: S(CMPI, 0, r8, 0, i8); break;
        case 6: if(it) S(ADDI, r8, r8, 0, i8); else S(ADDSI, r8, r8, 0, i8); break;
        case 7: if(it) S(ADDI, r8, r8, 0, -i8); else S(SUBSI, r8, r8, 0, i8); break;
        case 8: {
            int D = (w & 7) | (w >> 4 & 8), M = w >> 3 & 15;
            if(w & 0x400) switch(w >> 8 & 3) {
                case 0: if(D == 15) S(ADDPC, 0, 0, M, pc + 4); else if(M == 15) S(ADDI, D, D, 0, pc + 4); else if(D == 13) S(ADDRSP, D, D, M, 0); else S(ADDR_, D, D, M, 0); break;
                case 1: S(CMPR, 0, D, M, 0); break;
                case 2: if(D == 15) S(MOVPC, 0, 0, M, 0); else if(M == 15) S(MOVI, D, 0, 0, pc + 4); else if(D == 13) S(MOVSP, D, M, 0, 0); else S(MOVR, D, M, 0, 0); break;
                case 3: if(M == 15) break; if(w & 0x80) S(BLX, 0, 0, M, pc + 3); else S(BX, 0, 0, M, 0); break;
            } else {
                static const uint8_t f[16] = {O_ANDS, O_EORS, O_LSLS, O_LSRS, O_ASRS, O_ADCS, O_SBCS, O_RORS, O_TST, O_RSBS, O_CMPR, O_CMN, O_ORRS, O_MULS, O_BICS, O_MVNS};
                S(UND, d, d, n, 0); p->op = f[w >> 6 & 15]; p->x = it;                     /* (x: the flags are left alone) */
                if(p->op == O_RSBS) p->n = n;
            }
            break;
        }
        case 9: S(LDRL, r8, 0, 0, ((pc + 4) & ~3u) + i8 * 4); break;
        case 10: case 11: {
            static const uint8_t f[8] = {O_STRX, O_STRHX, O_STRBX, O_LDRSBX, O_LDRX, O_LDRHX, O_LDRBX, O_LDRSHX};
            S(UND, d, n, m, 0); p->op = f[w >> 9 & 7]; break;
        }
        case 12: S(STR, d, n, 0, i5 * 4); break;    case 13: S(LDR, d, n, 0, i5 * 4); break;
        case 14: S(STRB, d, n, 0, i5); break;       case 15: S(LDRB, d, n, 0, i5); break;
        case 16: S(STRH, d, n, 0, i5 * 2); break;   case 17: S(LDRH, d, n, 0, i5 * 2); break;
        case 18: S(STR, r8, 13, 0, i8 * 4); break;  case 19: S(LDR, r8, 13, 0, i8 * 4); break;
        case 20: S(MOVI, r8, 0, 0, ((pc + 4) & ~3u) + i8 * 4); break;
        case 21: S(ADDI, r8, 13, 0, i8 * 4); break;
        case 22: case 23:
            if((w & 0xFF00) == 0xB000) S(ADDSP, 13, 13, 0, w & 0x80 ? -(int)(w & 127) * 4 : (int)(w & 127) * 4);
            else if((w & 0xF500) == 0xB100) {
                uint32_t to = pc + 4 + ((w >> 2 & 62) | (w >> 3 & 64)); int z = w >> 11 & 1;
                p->n = d; p->x = z; Branch(p, b, z ? O_CBNZ : O_CBZ, O_CBFAR, to);
            }
            else if((w & 0xFF00) == 0xB200) { static const uint8_t f[4] = {O_SXTH, O_SXTB, O_UXTH, O_UXTB}; S(UND, d, 0, n, 0); p->op = f[w >> 6 & 3]; }
            else if((w & 0xFE00) == 0xB400 && (w & 0x1FF)) S(PUSH, 0, 0, __builtin_popcount(w & 0x1FF), (w & 255) | (w & 256) << 6);
            else if((w & 0xFE00) == 0xBC00 && (w & 0x1FF)) S(POP, 0, 0, __builtin_popcount(w & 0x1FF), (w & 255) | (w & 256) << 7);
            else if((w & 0xFF00) == 0xBA00 && (w & 0xC0) != 0x80) { static const uint8_t f[4] = {O_REV, O_REV16, O_UND, O_REVSH}; S(UND, d, 0, n, 0); p->op = f[w >> 6 & 3]; }
            else if((w & 0xFFE8) == 0xB660) S(RARE, 0, 0, 0, w);                            /* CPSIE, CPSID */
            else if((w & 0xFF00) == 0xBF00) p->op = w & 15 ? O_IT : O_NOP;
            break;
        case 24: S(STM, 1, r8, 0, i8); if(!i8) p->op = O_UND; break;
        case 25: S(LDM, !(i8 >> r8 & 1), r8, 0, i8); if(!i8) p->op = O_UND; break;
        case 26: case 27: { int c = w >> 8 & 15; if(c < 14) { p->x = c; Branch(p, b, O_BEQ + c, O_BFAR, pc + 4 + (int8_t)i8 * 2); } break; }        /* (14: UDF, 15: SVC) */
        case 28: p->x = 14; Branch(p, b, O_B, O_BFAR, pc + 4 + ((int32_t)(w << 21) >> 20)); break;
    }
    return 1;
}
static int One32(ArmI *p, const ArmCode *b, uint32_t pc, uint32_t w, uint32_t l) {
    int D = l >> 8 & 15, N = w & 15, M = l & 15, T = l >> 12, s = w >> 4 & 1, c, op;
    uint32_t i12 = (w << 1 & 0x800) | (l >> 4 & 0x700) | (l & 255), raw = w << 16 | l, here = (pc + 4) & ~3u;
    p->i = raw;
    if((w & 0xF800) == 0xF000 && (l & 0x8000)) {            /* branches and system instructions */
        uint32_t s1 = w >> 10 & 1, j1 = l >> 13 & 1, j2 = l >> 11 & 1;
        if(!(l & 0x5000)) {
            int cn = w >> 6 & 15;
            if(cn < 14) { p->x = cn; Branch(p, b, O_BEQ + cn, O_BFAR, pc + 4 + ((int32_t)((s1 << 20 | j2 << 19 | j1 << 18 | (w & 63) << 12 | (l & 2047) << 1) << 11) >> 11)); }
            else if((w & 0xFFF0) == 0xF3A0 && !(l & 0x700)) S(NOP, 0, 0, 0, 0);             /* the hints */
            else if((w & 0xFFF0) == 0xF3B0 && (l & 0xF0) >= 0x40 && (l & 0xF0) <= 0x60) S(NOP, 0, 0, 0, 0);  /* DSB, DMB, ISB */
            else p->op = O_RARE;                            /* MSR, MRS, CLREX */
        } else {
            uint32_t to = pc + 4 + ((int32_t)((s1 << 24 | (1 ^ j1 ^ s1) << 23 | (1 ^ j2 ^ s1) << 22 | (w & 1023) << 12 | (l & 2047) << 1) << 7) >> 7);
            if((l & 0x5000) == 0x5000) Branch(p, b, O_BL, O_BLFAR, to);
            else if((l & 0x5000) == 0x1000) { p->x = 14; Branch(p, b, O_B, O_BFAR, to); }
        }
    } else if((w & 0xFA00) == 0xF000) {                     /* data and a constant */
        uint32_t v = Expand(i12, &c);
        op = w >> 5 & 15;
        if(op == 2 && N == 15 && !s) S(MOVI, D, 0, 0, v);
        else if(op == 3 && N == 15 && !s) S(MOVI, D, 0, 0, ~v);
        else if((op == 8 || op == 13) && !s && D != 15) { S(ADDI, D, N, 0, op == 8 ? v : -v); if(D == 13) p->op = O_ADDSP; }
        else if(op == 13 && D == 15 && s) S(CMPI, 0, N, 0, v);
        else if((0x6D1F >> op & 1) && (D != 15 || s)) { S(DPI, D, N, c + 1, v); p->x = op | s << 4; }
    } else if((w & 0xFA00) == 0xF200) {
        int lsb = (l >> 10 & 28) | (l >> 6 & 3), wd = l & 31;
        switch(w >> 4 & 31) {
            case 0: if(N == 15) S(MOVI, D, 0, 0, here + i12); else { S(ADDI, D, N, 0, i12); if(D == 13) p->op = O_ADDSP; } break;
            case 10: if(N == 15) S(MOVI, D, 0, 0, here - i12); else { S(ADDI, D, N, 0, -i12); if(D == 13) p->op = O_ADDSP; } break;
            case 4: S(MOVI, D, 0, 0, i12 | N << 12); break;
            case 12: S(MOVT, D, 0, 0, (i12 | N << 12) << 16); break;
            case 20: if(lsb + wd < 32) S(SBFX, D, N, lsb, wd + 1); break;
            case 28: if(lsb + wd < 32) S(UBFX, D, N, lsb, wd + 1); break;
            case 22: if(wd >= lsb) { if(N == 15) S(BFC, D, 0, lsb, wd); else S(BFI, D, N, lsb, wd); } break;
            case 16: case 18: case 24: case 26: p->op = O_RARE; break;                      /* SSAT, USAT */
        }
    } else if((w & 0xFE00) == 0xEA00) {                     /* data and a register, shifted */
        int am = (l >> 10 & 28) | (l >> 6 & 3), ty = l >> 4 & 3;
        op = w >> 5 & 15;
        if(op == 6) { if(!s && !(l & 16)) p->op = O_RARE; return 2; }                       /* PKHBT, PKHTB */
        if((ty == 1 || ty == 2) && !am) am = 32;
        if(ty == 3 && !am) { ty = 4; am = 1; }              /* RRX */
        if(op == 2 && N == 15 && !am && !s) { if(D == 13) S(MOVSP, D, M, 0, 0); else S(MOVR, D, M, 0, 0); }
        else if(op == 2 && N == 15) { S(SHR, D, M, ty, am); p->x = s; }
        else if(op == 8 && !s && !am && D != 15) { S(ADDR_, D, N, M, 0); if(D == 13) p->op = O_ADDRSP; }
        else if((0x6D1F >> op & 1) && (D != 15 || s)) { S(DPR, D, N, M, am | ty << 8); p->x = op | s << 4; }
    } else if((w & 0xFE40) == 0xE840) {                     /* two registers, exclusive ones, the table jumps */
        int32_t o = (l & 255) * 4;
        if(w & 0x120) {
            if(!(w & 0x80)) o = -o;
            if(N == 15) { if(s) S(LDRDL, T, 0, D, here + o); return 2; }
            S(LDRD, T, N, D, o); if(!s) p->op = O_STRD;
            p->x = (w >> 8 & 1) | (w >> 4 & 2);
        } else if((w & 0xFFF0) == 0xE8D0 && (l & 0xFFE0) == 0xF000) { S(TBB, 0, N, M, 0); p->x = l >> 4 & 1; }
        else p->op = O_RARE;
    } else if((w & 0xFE40) == 0xE800) {
        int k = w >> 7 & 3;
        if((k == 1 || k == 2) && l && N != 15) { S(LDM, w >> 5 & 1, N, 0, l); if(!s) p->op = O_STM; p->x = k == 2; }
    } else if((w & 0xFE00) == 0xF800) {
        static const uint8_t ld[2][3] = {{O_LDRB, O_LDRH, O_LDR}, {O_LDRSB, O_LDRSH, O_UND}}, st[3] = {O_STRB, O_STRH, O_STR};
        int sz = w >> 5 & 3, sg = w >> 8 & 1; int32_t o = l & 255;
        if(sz == 3 || (sg && (sz == 2 || !s)) || (!s && N == 15)) return 2;
        op = s ? ld[sg][sz] : st[sz];
        if(s && T == 15) { if(sz == 2) p->op = O_RARE; else S(NOP, 0, 0, 0, 0); return 2; }  /* LDR PC; the others are PLD and PLI */
        if(N == 15) { S(LDRL, T, 0, op, w & 0x80 ? here + (l & 4095) : here - (l & 4095)); if(op != O_LDR) p->op = O_LDRP; if(op != O_LDR) p->x = 4; }
        else if(w & 0x80) { S(LDR, T, N, 0, l & 4095); p->op = op; }
        else if(l & 0x800) {
            int P = l >> 10 & 1, W = l >> 8 & 1;
            if(!(l & 0x200)) o = -o;
            if(P && !W) { S(LDR, T, N, 0, o); p->op = op; } else if(W) { S(LDRP, T, N, op, o); p->x = P | 2; }
        } else if(!(l & 0xFC0)) { S(LDRX, T, N, M, l >> 4 & 3); p->op = op - O_LDR + O_LDRX; }
    } else if((w & 0xFF80) == 0xFA00 && (l & 0xF0F0) == 0xF000) {
        static const uint8_t f[4] = {O_LSLS, O_LSRS, O_ASRS, O_RORS};
        S(LSLS, D, N, M, 0); p->op = f[w >> 5 & 3]; p->x = !s;
    } else if((w & 0xFF80) == 0xFA00 && (l & 0xF080) == 0xF080) {
        static const uint8_t f[8] = {O_SXTH, O_UXTH, O_RARE, O_RARE, O_SXTB, O_UXTB, O_UND, O_UND};
        op = f[w >> 4 & 7];
        if(op == O_RARE || op == O_UND || N != 15 || (l & 0x30)) p->op = op == O_UND ? O_UND : O_RARE; else { S(SXTH, D, 0, M, 0); p->op = op; }
    } else if((w & 0xFF80) == 0xFA80) {
        op = (w >> 4 & 3) << 2 | (l >> 4 & 3);
        if((l & 0xF0C0) == 0xF080 && (w & 0x40) == 0 && op > 3 && op != 8) {
            static const uint8_t f[16] = {0, 0, 0, 0, O_REV, O_REV16, O_RBIT, O_REVSH, 0, 0, 0, 0, O_CLZ};
            if(f[op]) { S(REV, D, 0, M, 0); p->op = f[op]; }
        } else if((l & 0xF000) == 0xF000) p->op = O_RARE;
    } else if((w & 0xFFF0) == 0xFB00 && !(l & 0xE0)) { S(MLA, D, N, M, T); if(l & 16) p->op = O_MLS; else if(T == 15) p->op = O_MUL; }
    else if((w & 0xFF80) == 0xFB00) p->op = O_RARE;
    else if((w & 0xFF80) == 0xFB80) {
        static const uint8_t f[8] = {O_SMULL, O_SDIV, O_UMULL, O_UDIV, O_SMLAL, O_UND, O_UMLAL, O_UND};
        op = w >> 4 & 7;
        if((l & 0xF0) == (op == 1 || op == 3 ? 0xF0 : 0)) { S(SMULL, D, N, M, T); p->op = f[op]; } else p->op = O_RARE;
    } else if((w & 0xEC00) == 0xEC00 && (l & 0x0E00) == 0x0A00) {                           /* the FPU */
        int dp = l >> 8 & 1, Dd = dp ? T | (w >> 2 & 16) : T << 1 | (w >> 6 & 1), Nn = dp ? N | (l >> 3 & 16) : N << 1 | (l >> 7 & 1), Mm = dp ? M | (l >> 1 & 16) : M << 1 | (l >> 5 & 1);
        if(w & 0x1000) { if((w & 0xFF00) == 0xFE00) p->op = O_RARE; return 2; }
        if((w & 0x0FE0) == 0x0C40) {
            if((l & 0xD0) != 0x10) return 2;
            if(!dp) { p->op = O_RARE; return 2; }
            if(Mm > 15) return 2;
            S(VMOVRRD, T, N, Mm, 0); if(!s) p->op = O_VMOVDRR;
        } else if((w & 0x0F20) == 0x0D00) {
            int32_t o = (l & 255) * 4;
            if(!(w & 0x80)) o = -o;
            if(dp && Dd > 15) return 2;
            S(VLDR, Dd, N, 0, o); p->op = dp ? s ? O_VLDR : O_VSTR : s ? O_VLDRS : O_VSTRS;
            if(N == 15) { if(s) { p->op = dp ? O_VLDRL : O_VLDRSL; p->i = here + o; } else S(UND, 0, 0, 0, raw); }
        } else if((w & 0x0E00) == 0x0C00) {
            int cnt = (l & 255) / (dp ? 2 : 1), W = w >> 5 & 1, k = w >> 7 & 3;
            if(!cnt || Dd + cnt > (dp ? 16 : 32) || !(k == 1 || (k == 2 && W)) || N == 15) return 2;
            S(VLDM, Dd, N, cnt, (l & 255) * 4); p->x = W | (k == 2) << 1 | dp << 2; if(!s) p->op = O_VSTM;
        } else if(l & 16) {                                 /* to and from the other registers */
            if(!dp && !(w & 0xE0)) { S(VMOVRS, T, Nn, 0, 0); if(!s) p->op = O_VMOVSR; }
            else if(dp && !(w & 0xC0) && !(l & 0x60) && Nn < 16) { S(VMOVRS, T, Nn * 2 + (w >> 5 & 1), 0, 0); if(!s) p->op = O_VMOVSR; }
            else if((w & 0xFFFF) == 0xEEF1 && !dp && T == 15) S(VMRS, 0, 0, 0, 0);
            else if((w & 0xFFEF) == 0xEEE1 && !dp) p->op = O_RARE;                          /* VMRS and VMSR of a register */
        } else {
            int o = (w >> 5 & 4) | (w >> 4 & 3), o3 = l >> 6 & 1, e = l >> 7 & 1;
            static const uint8_t f[8][2] = {{O_VMLA, O_VMLA}, {O_VMLA, O_VMLA}, {O_VMUL, O_VNMUL}, {O_VADD, O_VSUB}, {O_VDIV, O_UND}, {O_VFMA, O_VFMA}, {O_VFMA, O_VFMA}, {O_UND, O_UND}};
            op = f[o][o3];
            S(VADD, Dd, Nn, Mm, 0);
            /* the multiply-adds, bit 0: the product negated, bit 1: the other number negated */
            if(op == O_VMLA) p->x = o ? 2 | o3 : o3;
            if(op == O_VFMA) p->x = o == 5 ? 2 | o3 : o3;
            if(o == 7) {
                op = O_UND;
                if(!o3) { if(!e && !(l & 0x20)) { op = dp ? O_VMOVI : O_VMOVIS; p->i = N << 4 | M; } }
                else switch(N) {
                    case 0: op = e ? O_VABS : dp ? O_VMOV : O_VMOVS; break;
                    case 1: op = e ? O_VSQRT : O_VNEG; break;
                    case 4: op = O_VCMP; break;
                    case 5: op = O_VCMPZ; break;
                    case 7: if(e) { op = dp ? O_VCVTSD : O_VCVTDS; p->d = dp ? T << 1 | (w >> 6 & 1) : T | (w >> 2 & 16); if(!dp && p->d > 15) return 2; Dd = 0; break; }     /* fall through */
                    case 6: op = O_RARE; break;             /* VRINT */
                    case 8: op = e ? O_VCVTDI : O_VCVTDU; p->m = M << 1 | (l >> 5 & 1); Mm = 0; break;
                    case 12: case 13: if(e) { op = N == 13 ? O_VCVTID : O_VCVTUD; p->d = T << 1 | (w >> 6 & 1); } else op = O_RARE; Dd = 0; break;
                    case 10: case 11: case 14: case 15: op = O_RARE; Mm = 0; break;         /* fixed point */
                }
                if(op == O_RARE || op == O_UND) S(UND, 0, 0, 0, raw);
                Nn = 0;                                     /* (a part of the operation here) */
            }
            if(dp && (Dd > 15 || Nn > 15 || Mm > 15)) { S(UND, 0, 0, 0, raw); return 2; }
            if(!dp && op != O_VMOVS && op != O_VMOVIS && op != O_VCVTDS && op != O_UND && op != O_RARE) { p->i = op; op = O_FS; }      /* the singles: one operation, i says which */
            p->op = op;
        }
    }
    return 2;
}
#undef S
#define ITROOM 5                                /* an IT's instructions, and the way back */
static uint32_t Its(const uint16_t *h, uint32_t n) { uint32_t k = 0; for(uint32_t i = 0; i < n; i++) k += (h[i] & 0xFF00) == 0xBF00 && (h[i] & 15); return k; }
uint32_t ArmRoom(uint32_t base, uint32_t size) { return (size / 2 + 1 + Its((const uint16_t *)(uintptr_t)base, size / 2) * ITROOM) * sizeof(ArmI); }
void ArmReady(ArmCode *c, uint32_t base, uint32_t size, void *room) {
    uint32_t n = size / 2; ArmI *it = (ArmI *)room + n + 1;
    c->base = base; c->size = n * 2; c->code = room;
    for(uint32_t k = 0; k < n; k++) {
        ArmI *p = c->code + k; uint32_t pc = base + k * 2;
        One(p, c, pc, 0);
        if(p->op != O_IT) continue;
        int w = p->i, cond = w >> 4 & 15, count = 4 - __builtin_ctz(w);
        p->i = it - c->code; pc += 2;
        for(int j = 0; j < count; j++, it++) {
            int cc = j ? (cond & 14) | (w >> (4 - j) & 1) : cond;
            if((pc - base) / 2 >= n) { memset(it, 0, sizeof(*it)); it->op = O_UND; it->pc = pc; it->len = 1; continue; }
            pc += One(it, c, pc, 1) * 2;
            it->len = 1;
            if(cc < 14) { it->op2 = it->op; it->op = O_COND; it->cc = cc; }
        }
        memset(it, 0, sizeof(*it)); it->op = O_GOTO; it->i = (pc - base) / 2; it->pc = pc; it++;
        if((pc - base) / 2 > n) it[-1].op = O_UND;
    }
    memset(c->code + n, 0, sizeof(ArmI)); c->code[n].op = O_END; c->code[n].pc = base + n * 2; c->code[n].len = 1;
}

/* ---- the FPU's numbers. The PC's give the same bits, but for two things: which NaN comes out, and a multiply-add's single rounding ---- */
typedef union { double d; uint64_t q; } Dq; typedef union { float f; uint32_t w; } Sw;
static inline uint64_t Q(double d) { Dq u = {.d = d}; return u.q; }
static inline double Dbl(uint64_t q) { Dq u = {.q = q}; return u.d; }
static inline uint32_t W(float f) { Sw u = {.f = f}; return u.w; }
static inline float Sgl(uint32_t w) { Sw u = {.w = w}; return u.f; }
#define QUIET 0x0008000000000000ull
#define QUIETS 0x00400000u
static int IsNaN(uint64_t a) { return (a & ~(1ull << 63)) > 0x7FF0000000000000ull; }
static int IsNaNS(uint32_t a) { return (a & ~(1u << 31)) > 0x7F800000u; }
/* a signalling NaN first, then a quiet one, in the order of the operands; the default one if there is none */
static double __attribute__((noinline, cold)) NaN2(uint64_t a, uint64_t b) {
    if(IsNaN(a) && !(a & QUIET)) return Dbl(a | QUIET);
    if(IsNaN(b) && !(b & QUIET)) return Dbl(b | QUIET);
    return Dbl(IsNaN(a) ? a : IsNaN(b) ? b : 0x7FF8000000000000ull);
}
static float __attribute__((noinline, cold)) NaN2S(uint32_t a, uint32_t b) {
    if(IsNaNS(a) && !(a & QUIETS)) return Sgl(a | QUIETS);
    if(IsNaNS(b) && !(b & QUIETS)) return Sgl(b | QUIETS);
    return Sgl(IsNaNS(a) ? a : IsNaNS(b) ? b : 0x7FC00000u);
}
#define FIX(r, x, y) ({ double _r = (r); __builtin_expect(_r != _r, 0) ? NaN2(Q(x), Q(y)) : _r; })
#define FIXS(r, x, y) ({ float _r = (r); __builtin_expect(_r != _r, 0) ? NaN2S(W(x), W(y)) : _r; })

/* a * b + c, rounded once. mingw's fma() is not: its last bit is wrong one time in four */
#ifdef __aarch64__
static double PcFma(double a, double b, double c) { return __builtin_fma(a, b, c); }
static float PcFmaS(float a, float b, float c) { return __builtin_fmaf(a, b, c); }
#else
static double PcFma(double a, double b, double c) __attribute__((target("fma")));
static double PcFma(double a, double b, double c) { return _mm_cvtsd_f64(_mm_fmadd_sd(_mm_set_sd(a), _mm_set_sd(b), _mm_set_sd(c))); }
static float PcFmaS(float a, float b, float c) __attribute__((target("fma")));
static float PcFmaS(float a, float b, float c) { return _mm_cvtss_f32(_mm_fmadd_ss(_mm_set_ss(a), _mm_set_ss(b), _mm_set_ss(c))); }
#endif
static inline double Root(double x) { double r;
#ifdef __aarch64__
    __asm("fsqrt %d0, %d1" : "=w"(r) : "w"(x));
#else
    __asm("sqrtsd %1, %0" : "=x"(r) : "x"(x));
#endif
    return r;
}
static inline float RootS(float x) { float r;
#ifdef __aarch64__
    __asm("fsqrt %s0, %s1" : "=w"(r) : "w"(x));
#else
    __asm("sqrtss %1, %0" : "=x"(r) : "x"(x));
#endif
    return r;
}
static uint64_t Parts(double x, int *e) {       /* x = m * 2^e, m from 2^52 to below 2^53 */
    uint64_t q = Q(x), m = q & 0xFFFFFFFFFFFFFull; int k = q >> 52 & 0x7FF;
    if(k) { *e = k - 1075; return m | 1ull << 52; }
    k = __builtin_clzll(m) - 11; *e = -1074 - k;
    return m << k;
}
static double OwnFma(double a, double b, double c) {
    typedef unsigned __int128 Big;
    int ea, eb, e, ec, neg, nc;
    if(!isfinite(a) || !isfinite(b) || !isfinite(c) || a == 0 || b == 0) return a * b + c;      /* (nothing to round twice) */
    if(c == 0) return a * b;
    Big p = (Big)Parts(a, &ea) * Parts(b, &eb), q = (Big)Parts(c, &ec) << 73;
    int up = p >> 105 ? 20 : 21;                /* both with bit 125 the highest, so there is room for a carry above and for what is lost below */
    p <<= up; e = ea + eb - up; ec -= 73;
    neg = (Q(a) ^ Q(b)) >> 63; nc = Q(c) >> 63;
    if(ec > e) { Big t = p; p = q; q = t; int i = e; e = ec; ec = i; i = neg; neg = nc; nc = i; }
    int d = e - ec;
    if(d > 127) q = 1; else if(d) q = q >> d | ((q & (((Big)1 << d) - 1)) != 0);                /* (the lowest bit: something was there) */
    if(neg == nc) p += q; else if(p == q) return 0.0; else if(p > q) p -= q; else { p = q - p; neg = nc; }
    int top = p >> 64 ? 127 - __builtin_clzll((uint64_t)(p >> 64)) : 63 - __builtin_clzll((uint64_t)p), ex = top + e, r = top - 52;
    if(ex < -1022) r += -1022 - ex;             /* (a number too small for all its bits) */
    uint64_t m;
    if(r > 127) m = 0;
    else if(r <= 0) m = (uint64_t)p << -r;
    else {
        Big low = p & (((Big)1 << r) - 1), half = (Big)1 << (r - 1);
        m = (uint64_t)(p >> r);
        if(low > half || (low == half && (m & 1))) m++;
    }
    uint64_t v = ex < -1022 ? m : ((uint64_t)(ex + 1023) << 52) + (m - (1ull << 52));           /* (a carry goes on into the exponent) */
    if(ex > 1023 || v >> 52 >= 0x7FF) v = 0x7FFull << 52;
    return Dbl(v | (uint64_t)neg << 63);
}
static float OwnFmaS(float a, float b, float c) {           /* the product is exact in a double; the sum is made odd where bits were lost, so that rounding it again is right */
    double p = (double)a * b, s = p + c, t = s - p, lost = (p - (s - t)) + (c - t);
    if(isfinite(s) && lost != 0 && !(Q(s) & 1)) s = Dbl((lost > 0) == (s > 0) ? Q(s) + 1 : Q(s) - 1);
    return (float)s;
}
static double (*Fma)(double, double, double) = OwnFma; static float (*FmaS)(float, float, float) = OwnFmaS;
int ArmFused(int own) {
#ifdef __aarch64__
    int pc = !own;
#else
    int pc = !own && __builtin_cpu_supports("fma");
#endif
    Fma = pc ? PcFma : OwnFma; FmaS = pc ? PcFmaS : OwnFmaS;
    return pc;
}
#define SIGN (1ull << 63)
#define SIGNS (1u << 31)
static double Mla(int fused, int x, double d, double n, double m) {      /* x: 1, the product negated; 2, d negated */
    if(x & 2) d = Dbl(Q(d) ^ SIGN);
    if(!fused) {
        double p = FIX(n * m, n, m);
        if(x & 1) p = Dbl(Q(p) ^ SIGN);
        return FIX(d + p, d, p);
    }
    if(x & 1) n = Dbl(Q(n) ^ SIGN);
    double r = Fma(n, m, d);
    if(r == r) return r;
    uint64_t a = Q(d), b = Q(n), c = Q(m);
    int none = (isinf(n) && m == 0) || (isinf(m) && n == 0);              /* (no number, even if d is a quiet NaN) */
    if(IsNaN(a) && !(a & QUIET)) return Dbl(a | QUIET);
    if(none || (IsNaN(b) && !(b & QUIET)) || (IsNaN(c) && !(c & QUIET))) return NaN2(b, c);
    return IsNaN(a) ? d : NaN2(b, c);
}
static float MlaS(int fused, int x, float d, float n, float m) {
    if(x & 2) d = Sgl(W(d) ^ SIGNS);
    if(!fused) {
        float p = FIXS(n * m, n, m);
        if(x & 1) p = Sgl(W(p) ^ SIGNS);
        return FIXS(d + p, d, p);
    }
    if(x & 1) n = Sgl(W(n) ^ SIGNS);
    float r = FmaS(n, m, d);
    if(r == r) return r;
    uint32_t a = W(d), b = W(n), c = W(m);
    int none = (isinf(n) && m == 0) || (isinf(m) && n == 0);
    if(IsNaNS(a) && !(a & QUIETS)) return Sgl(a | QUIETS);
    if(none || (IsNaNS(b) && !(b & QUIETS)) || (IsNaNS(c) && !(c & QUIETS))) return NaN2S(b, c);
    return IsNaNS(a) ? d : NaN2S(b, c);
}
enum { NEAR_EVEN, TO_ZERO, NEAR_AWAY, UP, DOWN };
static double Whole(double x, int how) {
    if(x != x) return NaN2(Q(x), Q(x));
    double t = __builtin_trunc(x);
    switch(how) {
        case NEAR_EVEN: return __builtin_rint(x);
        case NEAR_AWAY: return fabs(x - t) >= 0.5 ? t + copysign(1, x) : t;
        case UP: return __builtin_ceil(x);
        case DOWN: return __builtin_floor(x);
    }
    return t;
}
static int32_t ToInt(double x, int bits) { double top = (double)(1ll << (bits - 1)); return x != x ? 0 : x >= top ? (int32_t)((1ll << (bits - 1)) - 1) : x < -top ? (int32_t)-(1ll << (bits - 1)) : (int32_t)x; }
static uint32_t ToUint(double x, int bits) { double top = (double)(1ll << bits); return !(x > 0) ? 0 : x >= top ? (uint32_t)((1ull << bits) - 1) : (uint32_t)x; }

/* ---- memory ---- */
#define FAR(a) __builtin_expect(0xC031u >> ((a) >> 28) & 1, 0)            /* registers, the flash, the first 64 KB: ArmPlace() */
#define AT(t, a, w) (*(t *)(uintptr_t)(FAR(a) ? ArmPlace(a, w) : (a)))
typedef uint32_t __attribute__((aligned(1), may_alias)) u32; typedef uint16_t __attribute__((aligned(1), may_alias)) u16; typedef uint64_t __attribute__((aligned(1), may_alias)) u64;
typedef int16_t __attribute__((aligned(1), may_alias)) i16; typedef uint8_t u8; typedef int8_t i8;

static uint32_t Shifted(uint32_t v, int ty, int n, uint32_t *c) {        /* ty: LSL, LSR, ASR, ROR, RRX */
    uint32_t was = *c;
    if(!n) return v;
    switch(ty) {
        case 0: *c = n > 32 ? 0 : n == 32 ? v & 1 : v >> (32 - n) & 1; return n >= 32 ? 0 : v << n;
        case 1: *c = n > 32 ? 0 : v >> (n - 1) & 1; return n >= 32 ? 0 : v >> n;
        case 2: if(n >= 32) { *c = v >> 31; return (int32_t)v >> 31; } *c = v >> (n - 1) & 1; return (int32_t)v >> n;
        case 3: v = Ror(v, n); *c = v >> 31; return v;
    }
    *c = v & 1;
    return v >> 1 | was << 31;
}
static int Cond(int c, uint32_t nz, uint32_t C, uint32_t V) {
    int n = nz >> 31, z = !nz, r;
    switch(c >> 1) {
        case 0: r = z; break;                   case 1: r = C; break;
        case 2: r = n; break;                   case 3: r = V; break;
        case 4: r = C && !z; break;             case 5: r = n == (int)V; break;
        case 6: r = !z && n == (int)V; break;   default: return 1;
    }
    return r ^ (c & 1);
}

/* ---- the instructions that compilers seldom make, from their bits as they are: 0, not known; 1, done; 2, a jump to a->t ---- */
static int32_t SSat(Arm *a, int64_t v, int bits) { int64_t hi = (1ll << (bits - 1)) - 1; if(v > hi) { a->q = 1; return (int32_t)hi; } if(v < -hi - 1) { a->q = 1; return (int32_t)(-hi - 1); } return (int32_t)v; }
static uint32_t USat(Arm *a, int64_t v, int bits) { int64_t hi = (1ll << bits) - 1; if(v > hi) { a->q = 1; return (uint32_t)hi; } if(v < 0) { a->q = 1; return 0; } return (uint32_t)v; }
static uint32_t Lanes(Arm *a, uint32_t x, uint32_t y, int op, int uns, int kind) {       /* SADD16 and its relations. kind: 0 sets GE, 1 saturates, 2 halves */
    uint32_t r = 0, ge = 0, q = a->q; int bits = (op & 3) ? 16 : 8;
    for(int k = 0; k < 32; k += bits) {
        int sub = op == 4 || op == 5 || (op == 2 && !k) || (op == 6 && k), j = op == 2 || op == 6 ? 16 - k : k;      /* (ASX and SAX cross the halves) */
        int32_t u = bits == 16 ? uns ? (int32_t)(uint16_t)(x >> k) : (int16_t)(x >> k) : uns ? (int32_t)(uint8_t)(x >> k) : (int8_t)(x >> k);
        int32_t v = bits == 16 ? uns ? (int32_t)(uint16_t)(y >> j) : (int16_t)(y >> j) : uns ? (int32_t)(uint8_t)(y >> j) : (int8_t)(y >> j);
        int32_t s = sub ? u - v : u + v;
        if(uns && !sub ? s >> bits : s >= 0) ge |= (bits == 16 ? 3u : 1u) << (k >> 3);
        if(kind == 1) s = uns ? (int32_t)USat(a, s, bits) : SSat(a, s, bits);
        if(kind == 2) s >>= 1;
        r |= ((uint32_t)s & (bits == 16 ? 0xFFFFu : 0xFFu)) << k;
    }
    a->q = q;                                   /* (these do not set it) */
    if(kind == 0) a->ge = ge;
    return r;
}
static int Rare(Arm *a, uint32_t raw) {
    uint32_t *r = a->r, w = raw >> 16, l = raw & 0xFFFF; int D = l >> 8 & 15, N = w & 15, M = l & 15, T = l >> 12;
    uint32_t n = r[N], m = r[M];
#define HALF(v, top) ((int32_t)(int16_t)((v) >> ((top) ? 16 : 0)))
    if(!w) {                                    /* CPSIE i, CPSID i. (f masks the faults: of no use here) */
        if(l & 2) ArmSpecial(16, 1, l >> 4 & 1);
        return (l & 3) != 0;
    }
    if((w & 0xFFF0) == 0xF3E0 && (l & 0xF000) == 0x8000) {                /* MRS */
        int s = l & 255; uint32_t v = 0;
        if(s < 8) { if(s < 4) v = (a->nz & 0x80000000u) | (uint32_t)!a->nz << 30 | a->c << 29 | a->v << 28 | a->q << 27 | a->ge << 16; if((s & 1) || s == 5) v |= ArmSpecial(5, 0, 0); }
        else v = s == 8 || s == 9 ? r[13] : ArmSpecial(s, 0, 0);
        r[D] = v;
        return 1;
    }
    if((w & 0xFFF0) == 0xF380 && (l & 0xF000) == 0x8000) {                /* MSR */
        int s = l & 255;
        if(s >= 4) { if(s == 8 || s == 9) return 0; ArmSpecial(s, 1, n); return 1; }
        if(l & 0x800) { a->nz = n >> 30 & 1 ? 0 : n >> 31 ? 0x80000000u : 1; a->c = n >> 29 & 1; a->v = n >> 28 & 1; a->q = n >> 27 & 1; }
        if(l & 0x400) a->ge = n >> 16 & 15;
        return 1;
    }
    if(raw == 0xF3BF8F2F) { a->marked = 0; return 1; }                    /* CLREX */
    if((w & 0xFFC0) == 0xF300 || (w & 0xFFC0) == 0xF380) {                /* SSAT, USAT, and for two halves */
        int uns = w >> 7 & 1, sh = (l >> 10 & 28) | (l >> 6 & 3), to = l & 31;
        if((w & 0x20) && !sh) {
            to &= 15;
            if(uns) r[D] = USat(a, HALF(n, 0), to) | USat(a, HALF(n, 1), to) << 16; else r[D] = (SSat(a, HALF(n, 0), to + 1) & 0xFFFF) | (uint32_t)SSat(a, HALF(n, 1), to + 1) << 16;
        } else {
            int32_t v = w & 0x20 ? (int32_t)n >> sh : (int32_t)(n << sh);
            r[D] = uns ? USat(a, v, to) : (uint32_t)SSat(a, v, to + 1);
        }
        return 1;
    }
    if((w & 0xFFF0) == 0xEAC0) {                                          /* PKHBT, PKHTB */
        int sh = (l >> 10 & 28) | (l >> 6 & 3);
        r[D] = l & 0x20 ? (n & 0xFFFF0000u) | ((uint32_t)((int32_t)m >> (sh ? sh : 31)) & 0xFFFF) : (n & 0xFFFF) | ((m << sh) & 0xFFFF0000u);
        return 1;
    }
    if((w & 0xFFE0) == 0xE840 || (w & 0xFFE0) == 0xE8C0) {                /* the exclusive ones, and the M33's with an order */
        int load = w >> 4 & 1, word = !(w & 0x80), kind = l >> 4 & 15, sz = word ? 2 : kind & 3; uint32_t at = n + (word ? (l & 255) * 4 : 0), ok = 1;
        if(!word && (sz == 3 || kind < 4 || (l & 0xF00) != 0xF00)) return 0;
        int plain = !word && kind >= 8 && kind < 12;                      /* LDA and STL: not exclusive */
        if(load) {
            r[T] = sz == 2 ? AT(u32, at, 0) : sz ? AT(u16, at, 0) : AT(u8, at, 0);
            if(!plain) { a->marked = 1; a->mark = ArmInterrupts; }
        } else {
            if(!plain) { ok = a->marked && a->mark == ArmInterrupts; a->marked = 0; }
            if(ok) { if(sz == 2) AT(u32, at, 1) = r[T]; else if(sz) AT(u16, at, 1) = (uint16_t)r[T]; else AT(u8, at, 1) = (uint8_t)r[T]; }
            if(!plain) r[word ? D : M] = !ok;
        }
        return 1;
    }
    if((w & 0xFF70) == 0xF850) {                                          /* LDR PC */
        uint32_t at, here = (a->pc + 4) & ~3u; int32_t o = l & 255;
        if(!(l & 0x200)) o = -o;
        if(N == 15) at = w & 0x80 ? here + (l & 4095) : here - (l & 4095);
        else if(w & 0x80) at = n + (l & 4095);
        else if(l & 0x800) { at = l & 0x400 ? n + o : n; if(l & 0x100) r[N] = n + o; }
        else if(!(l & 0xFC0)) at = n + (m << (l >> 4 & 3));
        else return 0;
        a->t = AT(u32, at, 0);
        return 2;
    }
    if((w & 0xFF80) == 0xFA00 && (l & 0xF0C0) == 0xF080) {                /* a part of a register made whole, and added */
        int k = w >> 4 & 7; uint32_t v = Ror(m, (l >> 4 & 3) * 8), x = N == 15 ? 0 : n;
        switch(k) {
            case 0: r[D] = x + (int16_t)v; return 1;    case 1: r[D] = x + (uint16_t)v; return 1;
            case 4: r[D] = x + (int8_t)v; return 1;     case 5: r[D] = x + (uint8_t)v; return 1;
            case 2: r[D] = ((x + (int8_t)v) & 0xFFFF) | ((x >> 16) + (int8_t)(v >> 16)) << 16; return 1;
            case 3: r[D] = ((x + (uint8_t)v) & 0xFFFF) | ((x >> 16) + (uint8_t)(v >> 16)) << 16; return 1;
        }
        return 0;
    }
    if((w & 0xFF80) == 0xFA80 && (l & 0xF000) == 0xF000) {
        int k = w >> 4 & 7, kind = l >> 4 & 15;
        if(kind < 7 && (kind & 3) != 3 && k != 3 && k != 7) { r[D] = Lanes(a, n, m, k, kind >> 2, kind & 3); return 1; }
        if(k == 0 && kind >= 8 && kind < 12) {
            int32_t v = (int32_t)n;
            if(kind & 1) v = SSat(a, (int64_t)v * 2, 32);
            r[D] = SSat(a, kind & 2 ? (int64_t)(int32_t)m - v : (int64_t)(int32_t)m + v, 32);
            return 1;
        }
        if(k == 2 && kind == 8) { uint32_t p = 0; for(int j = 0; j < 4; j++) if(a->ge >> j & 1) p |= 0xFFu << (j * 8); r[D] = (n & p) | (m & ~p); return 1; }
        return 0;
    }
    if((w & 0xFF80) == 0xFB00) {                                          /* multiplies */
        int k = w >> 4 & 7, kind = l >> 4 & 15; int64_t p, add = T == 15 ? 0 : (int32_t)r[T];
        if(kind > 3) return 0;
        switch(k) {
            case 1: p = HALF(n, kind & 2) * HALF(m, kind & 1) + add; break;
            case 3: if(kind & 2) return 0; p = ((int64_t)(int32_t)n * HALF(m, kind & 1) >> 16) + add; break;
            case 2: case 4:
                if(kind & 2) return 0;
                p = (int64_t)HALF(n, 0) * HALF(m, kind & 1); { int64_t p2 = (int64_t)HALF(n, 1) * HALF(m, !(kind & 1)); p = (k == 2 ? p + p2 : p - p2) + add; } break;
            case 5: if(kind & 2) return 0; r[D] = (uint32_t)((int64_t)((uint64_t)add << 32) + (int64_t)(int32_t)n * (int32_t)m + (kind ? 0x80000000ll : 0) >> 32); return 1;
            case 6: if(kind & 2) return 0; r[D] = (uint32_t)((int64_t)((uint64_t)add << 32) - (int64_t)(int32_t)n * (int32_t)m + (kind ? 0x80000000ll : 0) >> 32); return 1;
            case 7: { if(kind) return 0; uint32_t s = (uint32_t)add; for(int j = 0; j < 32; j += 8) { int u = (int)(n >> j & 255) - (int)(m >> j & 255); s += u < 0 ? -u : u; } r[D] = s; return 1; }
            default: return 0;
        }
        if(p != (int32_t)p) a->q = 1;
        r[D] = (uint32_t)p;
        return 1;
    }
    if((w & 0xFF80) == 0xFB80) {
        int k = w >> 4 & 7, kind = l >> 4 & 15; uint64_t v = r[T] | (uint64_t)r[D] << 32; int64_t p;
        if(k == 6 && kind == 6) v = (uint64_t)n * m + r[T] + r[D];        /* UMAAL */
        else if(k == 4 && (kind & 12) == 8) v += (int64_t)HALF(n, kind & 2) * HALF(m, kind & 1);
        else if((k == 4 || k == 5) && (kind & 14) == 12) { p = (int64_t)HALF(n, 1) * HALF(m, !(kind & 1)); v += (int64_t)HALF(n, 0) * HALF(m, kind & 1) + (k == 4 ? p : -p); }
        else return 0;
        r[T] = (uint32_t)v; r[D] = (uint32_t)(v >> 32);
        return 1;
    }
    if((l & 0x0E00) != 0x0A00) return 0;
    ArmFp *f = &a->f; int dp = l >> 8 & 1, Dd = dp ? T | (w >> 2 & 16) : T << 1 | (w >> 6 & 1), Nn = dp ? N | (l >> 3 & 16) : N << 1 | (l >> 7 & 1), Mm = dp ? M | (l >> 1 & 16) : M << 1 | (l >> 5 & 1);
    if((w & 0xFFE0) == 0xEC40) {                                          /* two singles */
        if(Mm > 30) return 0;
        if(w & 16) { r[T] = f->w[Mm]; r[N] = f->w[Mm + 1]; } else { f->w[Mm] = r[T]; f->w[Mm + 1] = r[N]; }
        return 1;
    }
    if(w == 0xEEF1 && (l & 16)) { r[T] = (a->fnz & 0x80000000u) | (uint32_t)!a->fnz << 30 | a->fc << 29 | a->fv << 28 | a->fpscr; return 1; }
    if(w == 0xEEE1 && (l & 16)) {
        uint32_t v = r[T];
        if(v & 0x07C00000) return 0;                                      /* (another rounding, small numbers as 0, one NaN for all) */
        a->fnz = v >> 30 & 1 ? 0 : v >> 31 ? 0x80000000u : 1; a->fc = v >> 29 & 1; a->fv = v >> 28 & 1;
        return 1;
    }
    if(l & 16) return 0;
    static const uint8_t how[4] = {NEAR_AWAY, NEAR_EVEN, UP, DOWN}; int mode; double x; int S1 = T << 1 | (w >> 6 & 1);
    if(w >> 12 == 15) {                                                   /* FPv5's own */
        if(!(w & 0x80)) {                                                 /* VSEL: EQ, VS, GE, GT */
            static const uint8_t cc[4] = {0, 6, 10, 12};
            if((l & 0x40) || (dp && (Dd > 15 || Nn > 15 || Mm > 15))) return 0;
            int from = Cond(cc[w >> 4 & 3], a->nz, a->c, a->v) ? Nn : Mm;
            if(dp) f->q[Dd] = f->q[from]; else f->w[Dd] = f->w[from];
            return 1;
        }
        if((w & 0xB0) == 0x80) {                                          /* VMAXNM, VMINNM: a number before a quiet NaN, and -0 below 0 */
            int min = l >> 6 & 1;
            if(dp) {
                if(Dd > 15 || Nn > 15 || Mm > 15) return 0;
                uint64_t u = f->q[Nn], v = f->q[Mm]; double g = f->d[Nn], h = f->d[Mm];
                if(IsNaN(u) || IsNaN(v)) f->q[Dd] = IsNaN(u) && (u & QUIET) && !IsNaN(v) ? v : IsNaN(v) && (v & QUIET) && !IsNaN(u) ? u : Q(NaN2(u, v));
                else f->q[Dd] = g == h ? (min ? u | v : u & v) : (g > h) ^ min ? u : v;
            } else {
                uint32_t u = f->w[Nn], v = f->w[Mm]; float g = f->s[Nn], h = f->s[Mm];
                if(IsNaNS(u) || IsNaNS(v)) f->w[Dd] = IsNaNS(u) && (u & QUIETS) && !IsNaNS(v) ? v : IsNaNS(v) && (v & QUIETS) && !IsNaNS(u) ? u : W(NaN2S(u, v));
                else f->w[Dd] = g == h ? (min ? u | v : u & v) : (g > h) ^ min ? u : v;
            }
            return 1;
        }
        if(!(l & 0x40) || (dp && Mm > 15)) return 0;
        mode = how[w & 3];
        if((w & 0xBC) == 0xB8 && !(l & 0x80)) goto whole;                 /* VRINTA, N, P, M */
        if((w & 0xBC) == 0xBC) { x = dp ? f->d[Mm] : f->s[Mm]; x = Whole(x, mode); f->w[S1] = l & 0x80 ? (uint32_t)ToInt(x, 32) : ToUint(x, 32); return 1; }
        return 0;
    }
    if((w & 0x0FB8) != 0x0EB0 && (w & 0x0FB8) != 0x0EB8) return 0;
    if((N == 12 || N == 13) && dp + 1 && Mm < (dp ? 16 : 32)) {           /* VCVTR: as FPSCR says, to the nearest */
        x = Whole(dp ? f->d[Mm] : f->s[Mm], NEAR_EVEN);
        f->w[S1] = N == 13 ? (uint32_t)ToInt(x, 32) : ToUint(x, 32);
        return 1;
    }
    if(N == 6 || N == 7) {                                                /* VRINTR, VRINTZ, VRINTX */
        mode = N == 6 && (l & 0x80) ? TO_ZERO : NEAR_EVEN;
    whole:
        if(dp) { if(Dd > 15 || Mm > 15) return 0; f->d[Dd] = Whole(f->d[Mm], mode); }
        else { uint32_t v = f->w[Mm]; f->s[Dd] = IsNaNS(v) ? Sgl(v | QUIETS) : (float)Whole(f->s[Mm], mode); }
        return 1;
    }
    if(N == 10 || N == 11 || N == 14 || N == 15) {                        /* fixed point */
        int bits = l & 0x80 ? 32 : 16, part = bits - ((M << 1) | (l >> 5 & 1)), uns = N & 1; double one;
        if(part < 0 || (dp && Dd > 15)) return 0;
        one = (double)(1ull << part);
        if(N < 12) {
            uint32_t v = dp ? (uint32_t)f->q[Dd] : f->w[Dd];
            x = (bits == 32 ? uns ? (double)v : (double)(int32_t)v : uns ? (double)(uint16_t)v : (double)(int16_t)v) / one;
            if(dp) f->d[Dd] = x; else f->s[Dd] = (float)x;
        } else {
            x = (dp ? f->d[Dd] : f->s[Dd]) * one;
            if(dp) f->q[Dd] = uns ? ToUint(x, bits) : (uint64_t)(int64_t)ToInt(x, bits); else f->w[Dd] = uns ? ToUint(x, bits) : (uint32_t)ToInt(x, bits);
        }
        return 1;
    }
    return 0;
}

/* ---- the processor ---- */
#define HERE 32                                 /* halfwords made ready at a time of code that is not a CSUB's */
int ArmRun(Arm *a, const ArmCode *b, uint32_t t) {
    static const void *const L[] = {
#define X(o) &&L_##o,
OPS(X)
#undef X
    };
    uint32_t *r = a->r, nz = a->nz, C = a->c, V = a->v, at, base = 0, size = 0; ArmFp *f = &a->f; const ArmI *ip = NULL, *code = NULL;
    ArmCode here; ArmI room[HERE + 1 + ITROOM * HERE]; int e;
    if(b) { base = b->base; size = b->size; code = b->code; }
    a->code = code; a->count = size / 2 + 1;
    r[14] = ARM_RETURN;
    goto jump;
#define NEXT goto *L[ip->op]
#define DONE do { ip += ip->len; NEXT; } while(0)
#define NZ(v) nz = (v)
#define ADDF(x, y, cy) ({ uint32_t _x = (x), _y = (y); uint64_t _q = (uint64_t)_x + _y + (cy); uint32_t _r = (uint32_t)_q; C = (uint32_t)(_q >> 32); V = (~(_x ^ _y) & (_x ^ _r)) >> 31; nz = _r; _r; })
#define SUBF(x, y) ({ uint32_t _x = (x), _y = (y), _r = _x - _y; C = _x >= _y; V = ((_x ^ _y) & (_x ^ _r)) >> 31; nz = _r; _r; })
#define POLL if(__builtin_expect(ArmStop != 0, 0)) ArmStopped(a)
#define STOP(why) do { a->pc = ip->pc; a->word = ip->i; return (why); } while(0)
#define ROOM if(__builtin_expect(r[13] < a->limit, 0)) STOP(ARM_STACK)
jump:
    if(!(t & 1)) { a->pc = t; return ARM_NOTCODE; }
    t--;
    if(t - base < size) { ip = code + ((t - base) >> 1); NEXT; }
    if(t >= ARM_CALLS) {
        if(t == ARM_RETURN - 1) return ARM_DONE;
        if((e = ArmCall(a, t)) != ARM_DONE) { a->pc = t; return e; }
        t = r[14];
        goto jump;
    }
    POLL;
    if((b = ArmFind(t)) != NULL) { base = b->base; size = b->size; code = b->code; }
    else { ArmReady(&here, t, HERE * 2, room); for(int k = HERE - 8; k < HERE; k++) if(room[k].op == O_IT) room[k].op = O_END;      /* (an IT whose instructions may not all be there: from its own start) */
        base = here.base; size = here.size; code = room; }
    a->code = code; a->count = size / 2 + 1;
    ip = code + ((t - base) >> 1);
    NEXT;
L_UND: STOP(ARM_UNKNOWN);
L_RARE:
    a->nz = nz; a->c = C; a->v = V; a->pc = ip->pc;
    e = Rare(a, ip->i);
    if(!e) STOP(ARM_UNKNOWN);
    nz = a->nz; C = a->c; V = a->v;
    if(e == 2) { t = a->t; goto jump; }
    DONE;
L_COND: if(Cond(ip->cc, nz, C, V)) goto *L[ip->op2]; DONE;
L_IT: L_GOTO: ip = code + ip->i; NEXT;
L_END: t = ip->pc | 1; if(ip->pc == base) size = 0; goto jump;
L_NOP: DONE;
L_MOVI: r[ip->d] = ip->i; DONE;
L_MOVSI: NZ(r[ip->d] = ip->i); DONE;
L_MOVR: r[ip->d] = r[ip->n]; DONE;
L_MOVSR: NZ(r[ip->d] = r[ip->n]); DONE;
L_MOVSP: r[13] = r[ip->n] & ~3u; ROOM; DONE;
L_ADDI: r[ip->d] = r[ip->n] + ip->i; DONE;
L_ADDSP: r[13] = (r[ip->n] + ip->i) & ~3u; ROOM; DONE;
L_ADDSI: r[ip->d] = ADDF(r[ip->n], ip->i, 0); DONE;
L_SUBSI: r[ip->d] = SUBF(r[ip->n], ip->i); DONE;
L_CMPI: SUBF(r[ip->n], ip->i); DONE;
L_ADDR_: r[ip->d] = r[ip->n] + r[ip->m]; DONE;
L_ADDRSP: r[13] = (r[ip->n] + r[ip->m]) & ~3u; ROOM; DONE;
L_ADDSR: r[ip->d] = ADDF(r[ip->n], r[ip->m], 0); DONE;
L_SUBSR: r[ip->d] = SUBF(r[ip->n], r[ip->m]); DONE;
L_CMPR: SUBF(r[ip->n], r[ip->m]); DONE;
L_LSLSI: at = r[ip->n]; C = at >> (32 - ip->i) & 1; NZ(r[ip->d] = at << ip->i); DONE;
L_LSRSI: at = r[ip->n]; C = at >> (ip->i - 1) & 1; NZ(r[ip->d] = at >> ip->i); DONE;
L_ASRSI: at = r[ip->n]; C = at >> (ip->i - 1) & 1; NZ(r[ip->d] = (int32_t)at >> ip->i); DONE;
#define ALU(v) at = (v); r[ip->d] = at; if(!ip->x) NZ(at); DONE
L_ANDS: ALU(r[ip->n] & r[ip->m]);
L_EORS: ALU(r[ip->n] ^ r[ip->m]);
L_ORRS: ALU(r[ip->n] | r[ip->m]);
L_BICS: ALU(r[ip->n] & ~r[ip->m]);
L_MVNS: ALU(~r[ip->m]);
L_MULS: ALU(r[ip->n] * r[ip->m]);
#define SH(ty) t = C; at = Shifted(r[ip->n], ty, r[ip->m] & 255, &t); r[ip->d] = at; if(!ip->x) { NZ(at); C = t; } DONE
L_LSLS: SH(0);
L_LSRS: SH(1);
L_ASRS: SH(2);
L_RORS: SH(3);
#define ARITH(v) if(ip->x) { uint32_t z = nz, c = C, o = V; at = v; nz = z; C = c; V = o; } else at = v; r[ip->d] = at; DONE
L_ADCS: ARITH(ADDF(r[ip->n], r[ip->m], C));
L_SBCS: ARITH(ADDF(r[ip->n], ~r[ip->m], C));
L_RSBS: ARITH(SUBF(0, r[ip->n]));
L_TST: NZ(r[ip->n] & r[ip->m]); DONE;
L_CMN: ADDF(r[ip->n], r[ip->m], 0); DONE;
L_DPI: at = ip->i; t = ip->m ? ip->m - 1u : C; goto dp;
L_DPR: t = C; at = Shifted(r[ip->m], ip->i >> 8, ip->i & 255, &t);
dp: {
    uint32_t x = r[ip->n], z = nz, c = C, o = V, v; int s = ip->x >> 4;
    switch(ip->x & 15) {
        case 0: v = x & at; goto logic;     case 1: v = x & ~at; goto logic;
        case 2: v = ip->n == 15 ? at : x | at; goto logic;      case 3: v = ip->n == 15 ? ~at : x | ~at; goto logic;
        case 4: v = x ^ at; logic: if(s) { nz = v; C = t; } goto put;
        case 8: v = ADDF(x, at, 0); break;  case 10: v = ADDF(x, at, C); break;
        case 11: v = ADDF(x, ~at, C); break; case 13: v = SUBF(x, at); break;
        default: v = SUBF(at, x); break;
    }
    if(!s) { nz = z; C = c; V = o; }
put: if(ip->d == 13) { r[13] = v & ~3u; ROOM; } else if(ip->d != 15) r[ip->d] = v;
    DONE;
}
L_SHR: t = C; at = Shifted(r[ip->n], ip->m, ip->i, &t); r[ip->d] = at; if(ip->x) { NZ(at); C = t; } DONE;
L_MUL: r[ip->d] = r[ip->n] * r[ip->m]; DONE;
L_MLA: r[ip->d] = r[ip->n] * r[ip->m] + r[ip->i]; DONE;
L_MLS: r[ip->d] = r[ip->i] - r[ip->n] * r[ip->m]; DONE;
#define LONG(v) { uint64_t q = (v); r[ip->i] = (uint32_t)q; r[ip->d] = (uint32_t)(q >> 32); } DONE
L_UMULL: LONG((uint64_t)r[ip->n] * r[ip->m]);
L_SMULL: LONG((int64_t)(int32_t)r[ip->n] * (int32_t)r[ip->m]);
L_UMLAL: LONG((uint64_t)r[ip->n] * r[ip->m] + (r[ip->i] | (uint64_t)r[ip->d] << 32));
L_SMLAL: LONG((int64_t)(int32_t)r[ip->n] * (int32_t)r[ip->m] + (int64_t)(r[ip->i] | (uint64_t)r[ip->d] << 32));
L_SDIV: { int32_t x = r[ip->n], y = r[ip->m]; r[ip->d] = !y ? 0 : y == -1 ? -(uint32_t)x : (uint32_t)(x / y); } DONE;       /* (by 0: 0) */
L_UDIV: r[ip->d] = r[ip->m] ? r[ip->n] / r[ip->m] : 0; DONE;
L_UBFX: r[ip->d] = r[ip->n] << (32 - ip->m - ip->i) >> (32 - ip->i); DONE;
L_SBFX: r[ip->d] = (int32_t)(r[ip->n] << (32 - ip->m - ip->i)) >> (32 - ip->i); DONE;
L_BFI: at = (0xFFFFFFFFu >> (31 - (ip->i - ip->m))) << ip->m; r[ip->d] = (r[ip->d] & ~at) | (r[ip->n] << ip->m & at); DONE;
L_BFC: r[ip->d] &= ~((0xFFFFFFFFu >> (31 - (ip->i - ip->m))) << ip->m); DONE;
L_MOVT: r[ip->d] = (r[ip->d] & 0xFFFF) | ip->i; DONE;
L_CLZ: r[ip->d] = r[ip->m] ? __builtin_clz(r[ip->m]) : 32; DONE;
L_RBIT: at = r[ip->m]; at = (at >> 1 & 0x55555555) | (at & 0x55555555) << 1; at = (at >> 2 & 0x33333333) | (at & 0x33333333) << 2; at = (at >> 4 & 0x0F0F0F0F) | (at & 0x0F0F0F0F) << 4; r[ip->d] = __builtin_bswap32(at); DONE;
L_SXTH: r[ip->d] = (int16_t)r[ip->m]; DONE;
L_SXTB: r[ip->d] = (int8_t)r[ip->m]; DONE;
L_UXTH: r[ip->d] = (uint16_t)r[ip->m]; DONE;
L_UXTB: r[ip->d] = (uint8_t)r[ip->m]; DONE;
L_REV: r[ip->d] = __builtin_bswap32(r[ip->m]); DONE;
L_REV16: at = r[ip->m]; r[ip->d] = (at >> 8 & 0xFF00FF) | (at & 0xFF00FF) << 8; DONE;
L_REVSH: r[ip->d] = (int16_t)__builtin_bswap16((uint16_t)r[ip->m]); DONE;
/* memory */
#define EA at = r[ip->n] + ip->i
#define EX at = r[ip->n] + (r[ip->m] << ip->i)
L_LDR: EA; r[ip->d] = AT(u32, at, 0); DONE;
L_LDRB: EA; r[ip->d] = AT(u8, at, 0); DONE;
L_LDRH: EA; r[ip->d] = AT(u16, at, 0); DONE;
L_LDRSB: EA; r[ip->d] = AT(i8, at, 0); DONE;
L_LDRSH: EA; r[ip->d] = AT(i16, at, 0); DONE;
L_STR: EA; AT(u32, at, 1) = r[ip->d]; DONE;
L_STRB: EA; AT(u8, at, 1) = (uint8_t)r[ip->d]; DONE;
L_STRH: EA; AT(u16, at, 1) = (uint16_t)r[ip->d]; DONE;
L_LDRX: EX; r[ip->d] = AT(u32, at, 0); DONE;
L_LDRBX: EX; r[ip->d] = AT(u8, at, 0); DONE;
L_LDRHX: EX; r[ip->d] = AT(u16, at, 0); DONE;
L_LDRSBX: EX; r[ip->d] = AT(i8, at, 0); DONE;
L_LDRSHX: EX; r[ip->d] = AT(i16, at, 0); DONE;
L_STRX: EX; AT(u32, at, 1) = r[ip->d]; DONE;
L_STRBX: EX; AT(u8, at, 1) = (uint8_t)r[ip->d]; DONE;
L_STRHX: EX; AT(u16, at, 1) = (uint16_t)r[ip->d]; DONE;
L_LDRL: at = ip->i; r[ip->d] = AT(u32, at, 0); DONE;                      /* (read each time: a CSUB may keep a variable among its constants) */
L_LDRP: {                                       /* with a change of the register (x: 1 before, 2 it is kept), or a constant beside the code (4) */
    uint32_t to = ip->x & 4 ? ip->i : r[ip->n] + ip->i, v = r[ip->d];
    at = ip->x & 5 ? to : r[ip->n];
    if(ip->n == 13 && (ip->x & 2) && to < a->limit) STOP(ARM_STACK);
    switch(ip->m) {
        case O_LDR: v = AT(u32, at, 0); break;      case O_LDRB: v = AT(u8, at, 0); break;
        case O_LDRH: v = AT(u16, at, 0); break;     case O_LDRSB: v = AT(i8, at, 0); break;
        case O_LDRSH: v = AT(i16, at, 0); break;    case O_STR: AT(u32, at, 1) = v; break;
        case O_STRB: AT(u8, at, 1) = (uint8_t)v; break;     default: AT(u16, at, 1) = (uint16_t)v; break;
    }
    if(ip->x & 2) r[ip->n] = to;
    if(ip->m < O_STR) r[ip->d] = v;
    DONE;
}
L_LDRD: { uint32_t to = r[ip->n] + ip->i, v, w; at = ip->x & 1 ? to : r[ip->n]; v = AT(u32, at, 0); at += 4; w = AT(u32, at, 0); if(ip->x & 2) r[ip->n] = to; r[ip->d] = v; r[ip->m] = w; } DONE;
L_LDRDL: at = ip->i; r[ip->d] = AT(u32, at, 0); at += 4; r[ip->m] = AT(u32, at, 0); DONE;
L_STRD: {
    uint32_t to = r[ip->n] + ip->i; at = ip->x & 1 ? to : r[ip->n];
    if(ip->n == 13 && (ip->x & 2) && to < a->limit) STOP(ARM_STACK);
    AT(u32, at, 1) = r[ip->d]; at += 4; AT(u32, at, 1) = r[ip->m]; if(ip->x & 2) r[ip->n] = to;
} DONE;
L_LDM: {
    uint32_t l = ip->i & 0x7FFF, k = 4 * __builtin_popcount(ip->i), to = ip->x ? r[ip->n] - k : r[ip->n] + k;
    at = ip->x ? to : r[ip->n];
    if(ip->d) r[ip->n] = to;
    for(; l; l &= l - 1, at += 4) r[__builtin_ctz(l)] = AT(u32, at, 0);
    if(ip->i >> 15) { t = AT(u32, at, 0); goto jump; }
} DONE;
L_STM: {
    uint32_t l = ip->i, k = 4 * __builtin_popcount(l), to = ip->x ? r[ip->n] - k : r[ip->n] + k;
    at = ip->x ? to : r[ip->n];
    if(ip->n == 13 && at < a->limit) STOP(ARM_STACK);
    for(; l; l &= l - 1, at += 4) AT(u32, at, 1) = r[__builtin_ctz(l)];
    if(ip->d) r[ip->n] = to;
} DONE;
L_PUSH: {
    uint32_t l = ip->i;
    at = r[13] - 4 * ip->m;
    if(__builtin_expect(at < a->limit, 0)) STOP(ARM_STACK);
    r[13] = at;
    for(; l; l &= l - 1, at += 4) *(u32 *)(uintptr_t)at = r[__builtin_ctz(l)];
} DONE;
L_POP: {
    uint32_t l = ip->i & 0x7FFF;
    at = r[13]; r[13] = at + 4 * ip->m;
    for(; l; l &= l - 1, at += 4) r[__builtin_ctz(l)] = *(u32 *)(uintptr_t)at;
    if(ip->i >> 15) { t = *(u32 *)(uintptr_t)at; goto jump; }
} DONE;
/* jumps */
#define BR(e) if(e) goto take; DONE
take: POLL; ip = code + ip->i; NEXT;
L_B: goto take;
L_BFAR: if(Cond(ip->x, nz, C, V)) { t = ip->i | 1; goto jump; } DONE;
L_BEQ: BR(!nz);
L_BNE: BR(nz);
L_BCS: BR(C);
L_BCC: BR(!C);
L_BMI: BR(nz >> 31);
L_BPL: BR(!(nz >> 31));
L_BVS: BR(V);
L_BVC: BR(!V);
L_BHI: BR(C && nz);
L_BLS: BR(!C || !nz);
L_BGE: BR(nz >> 31 == V);
L_BLT: BR(nz >> 31 != V);
L_BGT: BR(nz && nz >> 31 == V);
L_BLE: BR(!nz || nz >> 31 != V);
L_BL: r[14] = (ip->pc + 4) | 1; goto take;
L_BLFAR: r[14] = (ip->pc + 4) | 1; t = ip->i | 1; goto jump;
L_BX: t = r[ip->m]; goto jump;
L_BLX: t = r[ip->m]; r[14] = ip->i; goto jump;
L_MOVPC: t = r[ip->m] | 1; goto jump;
L_ADDPC: t = (r[ip->m] + ip->i) | 1; goto jump;
L_CBZ: BR(!r[ip->n]);
L_CBNZ: BR(r[ip->n]);
L_CBFAR: if(!r[ip->n] == !ip->x) { t = ip->i | 1; goto jump; } DONE;
L_TBB:
    at = (ip->n == 15 ? ip->pc + 4 : r[ip->n]) + (r[ip->m] << ip->x);
    t = (ip->pc + 4 + 2 * (ip->x ? AT(u16, at, 0) : AT(u8, at, 0))) | 1;
    goto jump;
/* the FPU */
#define DN f->d[ip->n]
#define DM f->d[ip->m]
#define DD f->d[ip->d]
L_VLDR: EA; f->q[ip->d] = AT(u64, at, 0); DONE;
L_VSTR: EA; AT(u64, at, 1) = f->q[ip->d]; DONE;
L_VLDRL: at = ip->i; f->q[ip->d] = AT(u64, at, 0); DONE;
L_VLDRS: EA; f->w[ip->d] = AT(u32, at, 0); DONE;
L_VSTRS: EA; AT(u32, at, 1) = f->w[ip->d]; DONE;
L_VLDRSL: at = ip->i; f->w[ip->d] = AT(u32, at, 0); DONE;
L_VLDM: L_VSTM: {
    uint32_t to = ip->x & 2 ? r[ip->n] - ip->i : r[ip->n] + ip->i; int load = ip->op == O_VLDM || (ip->op == O_COND && ip->op2 == O_VLDM);
    at = ip->x & 2 ? to : r[ip->n];
    if(ip->n == 13 && at < a->limit) STOP(ARM_STACK);
    for(int k = ip->d; k < ip->d + ip->m; k++)
        if(ip->x & 4) { if(load) f->q[k] = AT(u64, at, 0); else AT(u64, at, 1) = f->q[k]; at += 8; }
        else { if(load) f->w[k] = AT(u32, at, 0); else AT(u32, at, 1) = f->w[k]; at += 4; }
    if(ip->x & 1) r[ip->n] = to;
} DONE;
L_VMOV: f->q[ip->d] = f->q[ip->m]; DONE;
L_VMOVS: f->w[ip->d] = f->w[ip->m]; DONE;
L_VMOVI: f->q[ip->d] = FpConst(ip->i); DONE;
L_VMOVIS: f->w[ip->d] = FpConstS(ip->i); DONE;
L_VMRS: nz = a->fnz; C = a->fc; V = a->fv; DONE;
L_VMOVRRD: { uint64_t q = f->q[ip->m]; r[ip->d] = (uint32_t)q; r[ip->n] = (uint32_t)(q >> 32); } DONE;
L_VMOVDRR: f->q[ip->m] = r[ip->d] | (uint64_t)r[ip->n] << 32; DONE;
L_VMOVRS: r[ip->d] = f->w[ip->n]; DONE;
L_VMOVSR: f->w[ip->n] = r[ip->d]; DONE;
L_VADD: DD = FIX(DN + DM, DN, DM); DONE;
L_VSUB: DD = FIX(DN - DM, DN, DM); DONE;
L_VMUL: DD = FIX(DN * DM, DN, DM); DONE;
L_VNMUL: f->q[ip->d] = Q(FIX(DN * DM, DN, DM)) ^ SIGN; DONE;
L_VDIV: DD = FIX(DN / DM, DN, DM); DONE;
L_VMLA: DD = Mla(0, ip->x, DD, DN, DM); DONE;
L_VFMA: DD = Mla(1, ip->x, DD, DN, DM); DONE;
L_VNEG: f->q[ip->d] = f->q[ip->m] ^ SIGN; DONE;
L_VABS: f->q[ip->d] = f->q[ip->m] & ~SIGN; DONE;
L_VSQRT: DD = FIX(Root(DM), DM, DM); DONE;
#define FCMP(x, y) do { double p = (x), q = (y); a->fc = !(p < q); a->fv = 0; if(p == q) a->fnz = 0; else if(p < q) a->fnz = 0x80000000u; else { a->fnz = 1; if(!(p > q)) a->fv = 1; } } while(0)
L_VCMP: FCMP(DD, DM); DONE;
L_VCMPZ: FCMP(DD, 0.0); DONE;
L_VCVTDI: DD = (int32_t)f->w[ip->m]; DONE;
L_VCVTDU: DD = f->w[ip->m]; DONE;
L_VCVTID: f->w[ip->d] = (uint32_t)ToInt(DM, 32); DONE;
L_VCVTUD: f->w[ip->d] = ToUint(DM, 32); DONE;
L_VCVTSD: { uint64_t q = f->q[ip->m]; if(IsNaN(q)) f->w[ip->d] = (uint32_t)(q >> 32 & SIGNS) | 0x7FC00000u | (uint32_t)(q >> 29 & 0x3FFFFF); else f->s[ip->d] = (float)DM; } DONE;
L_VCVTDS: { uint32_t w = f->w[ip->m]; if(IsNaNS(w)) f->q[ip->d] = (uint64_t)(w & SIGNS) << 32 | 0x7FF8000000000000ull | (uint64_t)(w & 0x3FFFFF) << 29; else DD = f->s[ip->m]; } DONE;
L_FS: {
    float n = f->s[ip->n], m = f->s[ip->m], *d = &f->s[ip->d]; uint32_t w = f->w[ip->m];
    switch(ip->i) {
        case O_VADD: *d = FIXS(n + m, n, m); break;         case O_VSUB: *d = FIXS(n - m, n, m); break;
        case O_VMUL: *d = FIXS(n * m, n, m); break;         case O_VNMUL: f->w[ip->d] = W(FIXS(n * m, n, m)) ^ SIGNS; break;
        case O_VDIV: *d = FIXS(n / m, n, m); break;
        case O_VMLA: *d = MlaS(0, ip->x, *d, n, m); break;  case O_VFMA: *d = MlaS(1, ip->x, *d, n, m); break;
        case O_VNEG: f->w[ip->d] = w ^ SIGNS; break;        case O_VABS: f->w[ip->d] = w & ~SIGNS; break;
        case O_VSQRT: *d = FIXS(RootS(m), m, m); break;
        case O_VCMP: FCMP(*d, m); break;                    case O_VCMPZ: FCMP(*d, 0.0); break;
        case O_VCVTDI: *d = (float)(int32_t)w; break;       case O_VCVTDU: *d = (float)w; break;
        case O_VCVTID: f->w[ip->d] = (uint32_t)ToInt(m, 32); break;
        case O_VCVTUD: f->w[ip->d] = ToUint(m, 32); break;
        default: goto L_UND;
    }
} DONE;
}
