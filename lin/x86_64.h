/* What lin/os.c has of an Intel or AMD processor. The registers by the numbers its instructions have for them */
static const uint8_t Greg[16] = {REG_RAX, REG_RCX, REG_RDX, REG_RBX, REG_RSP, REG_RBP, REG_RSI, REG_RDI, REG_R8, REG_R9, REG_R10, REG_R11, REG_R12, REG_R13, REG_R14, REG_R15};
#define R(c, n) (*(unsigned long long *)&(c)->uc_mcontext.gregs[Greg[n]])
static int Registers(ucontext_t *c, unsigned long long *r) { for(int i = 0; i < 16; i++) r[i] = R(c, i); return 16; }
static const char *RegisterName(int i) { static const char *const n[] = {"rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"}; return n[i]; }
static int Writes(ucontext_t *c) { return c->uc_mcontext.gregs[REG_ERR] >> 1 & 1; }
static int IsReturn(uint64_t a) { uint8_t b[5]; return Peek(a - 5, b, 5) && (b[0] == 0xE8 || b[3] == 0xFF || b[2] == 0xFF); }       /* after a call */
/* a whole-number division by zero, or one whose answer does not fit: the ARM gives 0 (so the remainder is the number), or
   the lowest number, and goes on, where an Intel processor stops. The answer is put in and the instruction passed over */
static int Divide(ucontext_t *c) {
    uint8_t *p = (uint8_t *)(uintptr_t)PC(c), op; int rex = 0, w16 = 0, n = 0, bits;
    while(p[n] == 0x66 || p[n] == 0xF2 || p[n] == 0xF3 || p[n] == 0x2E || p[n] == 0x3E) w16 |= p[n++] == 0x66;
    if((p[n] & 0xF0) == 0x40) rex = p[n++];
    op = p[n++];
    if(op != 0xF7 && op != 0xF6) return 0;
    int m = p[n++], mod = m >> 6, reg = m >> 3 & 7, rm = m & 7;
    if(reg < 6) return 0;                       /* 6: div, 7: idiv */
    if(mod != 3) {
        int base = rm;
        if(rm == 4) base = p[n++] & 7;
        if(mod == 1) n++; else if(mod == 2 || (mod == 0 && base == 5)) n += 4;
    }
    bits = op == 0xF6 ? 8 : rex & 8 ? 64 : w16 ? 16 : 32;
    /* which of the two: the divisor is not looked at, but -1 is the only one that overflows a number its own width */
    int over = 0; uint64_t a = R(c, 0), d = R(c, 2);
    if(reg == 7) {
        if(bits == 64) over = a == 0x8000000000000000ull && d == ~0ull;
        else if(bits == 32) over = (uint32_t)a == 0x80000000u && (uint32_t)d == 0xFFFFFFFFu;
        if(over && mod == 3) { uint64_t v = R(c, rm | (rex & 1) << 3); if(bits == 32 ? !(uint32_t)v : !v) over = 0; }      /* (the register can be looked at, so 0 is told from -1) */
    }
    if(bits == 8) R(c, 0) = (a & ~0xFFFFull) | (a & 0xFF) << 8;
    else if(bits == 16) { R(c, 0) = a & ~0xFFFFull; R(c, 2) = (d & ~0xFFFFull) | (a & 0xFFFF); }
    else if(bits == 32) { R(c, 0) = over ? (uint32_t)a : 0; R(c, 2) = over ? 0 : (uint32_t)a; }
    else { R(c, 0) = over ? a : 0; R(c, 2) = over ? 0 : a; }
    PC(c) += n;
    return 1;
}
/* address 0 and a little above: the register that holds the address is moved into LowRam for that one instruction, which the processor then stops after (the trap flag),
   and put back */
static struct { int reg, string; uint64_t was, now; } Low[2] = {{-1}, {-1}};
static int LowBase(const uint8_t *p, int *string) {        /* which register: its number, or -1 */
    int n = 0, rex = 0, op, map = 1, m, base;
    *string = 0;
    while(p[n] == 0x66 || p[n] == 0xF2 || p[n] == 0xF3 || p[n] == 0x2E || p[n] == 0x3E || p[n] == 0x26 || p[n] == 0x36 || p[n] == 0xF0) n++;
    if(p[n] == 0xC5) { rex = 0; map = 2; n += 2; }          /* (VEX) */
    else if(p[n] == 0xC4) { rex = !(p[n + 1] & 0x20); map = 2; n += 3; }
    else {
        if((p[n] & 0xF0) == 0x40) rex = p[n++] & 1;
        if(p[n] == 0x0F) { map = 2; n++; if(p[n] == 0x38 || p[n] == 0x3A) n++; }
    }
    op = p[n++];
    if(map == 1) {
        if(op == 0xA4 || op == 0xA5 || op == 0xA6 || op == 0xA7) { *string = 1; return -2; }       /* (two addresses) */
        if(op == 0xAA || op == 0xAB || op == 0xAE || op == 0xAF) { *string = 1; return 7; }
        if(op == 0xAC || op == 0xAD) { *string = 1; return 6; }
        if(op >= 0xA0 && op <= 0xA3) return -1;
    }
    m = p[n++]; base = m & 7;
    if(m >> 6 == 3) return -1;
    if(base == 4) { base = p[n] & 7; if(base == 5 && !(m >> 6)) return -1; }
    else if(base == 5 && !(m >> 6)) return -1;
    return base | rex << 3;
}
static int LowMemory(ucontext_t *c, uint32_t at, int isr) {
    static int said; int s, b = LowBase((const uint8_t *)(uintptr_t)PC(c), &s);
    if(b == -2) b = R(c, 6) < 0x10000 ? 6 : 7;
    if(b < 0 || b == 4 || (Low[isr].reg >= 0 && s != Low[isr].string)) return 0;
    if(said++ < 20) OsLog("the program uses address %X, at %llX", at, PC(c));
    Low[isr].reg = b; Low[isr].was = R(c, b); Low[isr].now = R(c, b) += (uintptr_t)LowRam; Low[isr].string = s;
    c->uc_mcontext.gregs[REG_EFL] |= 0x100;
    return 1;
}
static int LowDone(ucontext_t *c, int isr) {
    int b = Low[isr].reg;
    if(b < 0) return 0;
    if(Low[isr].string) R(c, b) -= (uintptr_t)LowRam; else if(R(c, b) == Low[isr].now) R(c, b) = Low[isr].was;
    Low[isr].reg = -1; c->uc_mcontext.gregs[REG_EFL] &= ~0x100ll;
    return 1;
}
