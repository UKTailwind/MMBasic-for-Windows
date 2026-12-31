/* What lin/os.c has of a 64-bit ARM processor (a Raspberry Pi 4, a Pi 5) */
#define R(c, n) ((c)->uc_mcontext.regs[n])
static int Registers(ucontext_t *c, unsigned long long *r) { for(int i = 0; i < 31; i++) r[i] = R(c, i); return 31; }
static const char *RegisterName(int i) { static char n[31][5]; if(!n[i][0]) sprintf(n[i], "x%d", i); return n[i]; }
static int Writes(ucontext_t *c) {              /* a store, not a load: the kernel puts the processor's own word of it behind the registers */
    for(const struct _aarch64_ctx *h = (const void *)c->uc_mcontext.__reserved; h->magic && h->size; h = (const void *)((const char *)h + h->size))
        if(h->magic == ESR_MAGIC) return ((const struct esr_context *)h)->esr >> 6 & 1;
    return 0;
}
static int IsReturn(uint64_t a) { uint32_t w; return !(a & 3) && Peek(a - 4, &w, 4) && ((w & 0xFC000000u) == 0x94000000u || (w & 0xFFFFFC1Fu) == 0xD63F0000u); }        /* after a call */
static int Divide(ucontext_t *c) { (void)c; return 0; }     /* (this processor gives 0 for a division by zero, as the CMM2's does) */
/* address 0 and a little above: the register that holds the address is moved into LowRam, and the one instruction is run elsewhere, with a breakpoint after it. Then the
   register is put back and the program goes on behind the instruction */
static struct { int reg, back; uint64_t was, now, next; } Low[2] = {{-1}, {-1}};
static int LowBase(uint32_t w, int *back) {     /* which register has the address, or -1; back: the instruction changes it */
    int n = w >> 5 & 31;
    *back = 0;
    if((w & 0xFFFFFFE0u) == 0xD50B7420u) return (w & 31) == 31 ? -1 : (int)(w & 31);    /* dc zva: a block set to 0 (memset's) */
    if((w & 0x0A000000u) != 0x08000000u || (w & 0x3B000000u) == 0x18000000u || n == 31) return -1;       /* no load or store, or one from beside the code, or of the stack */
    if((w & 0x3A000000u) == 0x28000000u) *back = w >> 23 & 1;               /* a pair */
    else if((w & 0x3B200000u) == 0x38000000u) *back = w >> 10 & 1;          /* one */
    else if((w & 0xBE800000u) == 0x0C800000u) *back = 1;                    /* several vectors */
    return n;
}
static int LowMemory(ucontext_t *c, uint32_t at, int isr) {
    static int said; static uint32_t *step; uint32_t w = *(const uint32_t *)(uintptr_t)PC(c); int back, b = LowBase(w, &back);
    if(b < 0 || Low[isr].reg >= 0) return 0;
    if(!step && (step = mmap(NULL, Page, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0)) == MAP_FAILED) { step = NULL; return 0; }
    if(said++ < 20) OsLog("the program uses address %X, at %llX", at, (unsigned long long)PC(c));
    uint32_t *s = step + 32 * isr;
    if(s[0] != w) { s[0] = w; s[1] = 0xD4200000u; __builtin___clear_cache((char *)s, (char *)(s + 2)); }          /* it, and brk #0 */
    Low[isr].reg = b; Low[isr].back = back; Low[isr].was = R(c, b); Low[isr].now = R(c, b) += (uintptr_t)LowRam; Low[isr].next = PC(c) + 4;
    PC(c) = (uintptr_t)s;
    return 1;
}
static int LowDone(ucontext_t *c, int isr) {
    int b = Low[isr].reg;
    if(b < 0) return 0;
    if(Low[isr].back) R(c, b) -= (uintptr_t)LowRam; else if(R(c, b) == Low[isr].now) R(c, b) = Low[isr].was;      /* (else it was loaded) */
    PC(c) = Low[isr].next; Low[isr].reg = -1;
    return 1;
}
