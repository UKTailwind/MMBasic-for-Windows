/* arm_run.c: runs the instructions that arm.py made up, with made-up numbers: for ARM (under qemu-arm) with the processor itself, for Windows with win/arm.c.
   arm_run CASES OUT [plain | loose | own]: loose, none of the code made ready beforehand; own, with arm.c's own multiply-add. Both write each run's registers, flags
   and FPU, and a sum of the memory. Everything lies at the same addresses in both. */
#include <stdint.h>
#define DATA 0x30000000u                /* the memory; the stack pointer and the bases are in its middle */
#define CODE 0x30010000u
#define MID (DATA + 0x8000)
#define SPAN 512
#define SETS 8                          /* runs of a case, each with other numbers */
typedef struct { uint16_t code[24]; uint8_t fp, base, index, pad; uint32_t seed; } Case;                /* fp: 1 doubles, 2 singles; base, index: registers, or 255 */
typedef struct { uint32_t r[15], flags; uint64_t d[16]; uint32_t fflags, sum; } State;
static uint32_t rnd;
static uint32_t Rnd(void) { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return rnd; }
static uint32_t Int(void) {
    static const uint32_t s[16] = {0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x80000001, 0x7FFF, 0x8000, 0xFFFF8000, 0xFFFF, 0x80, 0xFF, 0xFFFFFF80, 0x7FFF7FFF, 0x80008000, 0x10000};
    uint32_t k = Rnd(), v = Rnd();
    return k & 1 ? v : k & 2 ? s[k >> 4 & 15] : k & 4 ? v & 63 : (uint32_t)((int32_t)v >> (k >> 4 & 31));
}
static uint64_t Num(void) {
    static const uint64_t s[32] = {0, 1ull << 63, 0x3FF0000000000000, 0xBFF0000000000000, 0x7FF0000000000000, 0xFFF0000000000000, 0x7FF8000000000000, 0xFFF8000000012345, 0x7FF0000000000001,
        0xFFF4000000000077, 1, 0x800FFFFFFFFFFFFF, 0x7FEFFFFFFFFFFFFF, 0x0010000000000000, 0x3FE0000000000000, 0xBFE0000000000000, 0x4004000000000000, 0xC00C000000000000, 0x41DFFFFFFFC00000,
        0x41E0000000000000, 0xC1E0000000000000, 0xC1E0000000200000, 0x41EFFFFFFFE00000, 0x41EFFFFFFFF00000, 0x41F0000000000000, 0x3FDFFFFFFFFFFFFF, 0x3FEFFFFFFFFFFFFF, 0x4330000000000001,
        0x7FFFFFFFFFFFFFFF, 0x3CA0000000000000, 0x3FF0000000000001, 0x36A0000000000000};
    uint32_t k = Rnd(); uint64_t v = (uint64_t)Rnd() << 32 | Rnd();
    if((k & 3) == 0) return s[k >> 4 & 31];
    if((k & 15) == 1) return v;
    if((k & 3) == 1) return (v & 0x800FFFFFFFFFFFFF) | (uint64_t)(1023 - 3 + (k >> 4 & 7)) << 52;              /* near 1: sums that cancel */
    if((k & 3) == 2) return (v & 0x800FFFFF00000000) | (uint64_t)(1023 + (k >> 4 & 63) - 20) << 52;             /* few bits */
    return (v & 0x800FFFFFFFFFFFFF) | (uint64_t)(1023 - 32 + (k >> 4 & 63)) << 52;
}
static uint32_t NumS(void) {
    static const uint32_t s[32] = {0, 0x80000000, 0x3F800000, 0xBF800000, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC01234, 0x7F800001, 0xFFA00077, 1, 0x807FFFFF, 0x7F7FFFFF, 0x00800000, 0x3F000000,
        0xBF000000, 0x40200000, 0xC0600000, 0x4EFFFFFF, 0x4F000000, 0xCF000000, 0xCF000001, 0x4F7FFFFF, 0x4F800000, 0x3EFFFFFF, 0x3F7FFFFF, 0x4B000001, 0x7FFFFFFF, 0x33800000, 0x3F800001, 0x34000000, 0x20000000};
    uint32_t k = Rnd(), v = Rnd();
    if((k & 3) == 0) return s[k >> 4 & 31];
    if((k & 15) == 1) return v;
    if((k & 3) == 1) return (v & 0x807FFFFF) | (127 - 3 + (k >> 4 & 7)) << 23;
    return (v & 0x807FFFFF) | (127 - 16 + (k >> 4 & 31)) << 23;
}
static void Make(const Case *c, State *s) {
    rnd = c->seed;
    for(int i = 0; i < 13; i++) s->r[i] = Int();
    uint32_t m = MID, b = Rnd();
    if(c->base < 13) s->r[c->base] = m + (b & 0x3C);
    if(c->index < 13) s->r[c->index] = Rnd() & 28;
    s->r[13] = m; s->r[14] = 0xFFFFFFFF;
    s->flags = Rnd() & 0xF80F0000; if((s->flags >> 30) == 3) s->flags &= 0xBFFFFFFF;                          /* (N and Z together are what no instruction gives) */
    for(int i = 0; i < 16; i++) s->d[i] = c->fp == 2 ? NumS() | (uint64_t)NumS() << 32 : Num();
    s->fflags = 0;
    uint32_t *p = (uint32_t *)(uintptr_t)(m - SPAN / 2);
    for(int i = 0; i < SPAN / 4; i++) p[i] = Rnd();
}
static uint32_t Sum(void) { uint32_t *p = (uint32_t *)(uintptr_t)(MID - SPAN / 2), h = 0; for(int i = 0; i < SPAN / 4; i++) h = (h ^ p[i]) * 16777619; return h; }
static void Put(const Case *c, uint32_t end) {                         /* the code, and the way out: LDR PC,[PC,#] */
    uint16_t *h = (uint16_t *)CODE; int i;
    for(i = 0; i < 24; i++) h[i] = c->code[i];
    for(; i < 40; i++) h[i] = 0xBF00;
    h[40] = 0xF8DF; h[41] = 0xF000 | (0x100 - 84); *(uint32_t *)(CODE + 0x100) = end;
}
#ifdef __arm__
static long Sys(long n, long a, long b, long c, long d, long e, long f) {
    register long r7 asm("r7") = n, r0 asm("r0") = a, r1 asm("r1") = b, r2 asm("r2") = c, r3 asm("r3") = d, r4 asm("r4") = e, r5 asm("r5") = f;
    asm volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7) : "memory"); return r0;
}
void Go(State *s); void Out(void);
asm(".text\n.arm\n.balign 4\n.global Go, Out\n.type Go, %function\n.type Out, %function\nGo: push {r4-r12, lr}\n vpush {d8-d15}\n str sp, 90f\n str r0, 91f\n ldr r1, [r0, #60]\n msr APSR_nzcvqg, r1\n add r1, r0, #64\n vldm r1, {d0-d15}\n"
    " ldr sp, [r0, #52]\n ldr lr, [r0, #56]\n ldm r0, {r0-r12}\n ldr pc, 92f\n"
    "Out: str r0, 93f\n ldr r0, 91f\n stmib r0, {r1-r14}\n mov r2, r0\n ldr r1, 93f\n str r1, [r2]\n mrs r1, CPSR\n str r1, [r2, #60]\n add r1, r2, #64\n vstm r1, {d0-d15}\n vmrs r1, fpscr\n str r1, [r2, #192]\n"
    " mov r1, #0\n vmsr fpscr, r1\n ldr sp, 90f\n vpop {d8-d15}\n pop {r4-r12, pc}\n90: .word 0\n91: .word 0\n92: .word 0x30010001\n93: .word 0\n");
void *memcpy(void *d, const void *s, unsigned n) { char *p = d; const char *q = s; while(n--) *p++ = *q++; return d; }
void *memset(void *d, int c, unsigned n) { char *p = d; while(n--) *p++ = c; return d; }
static char out[1 << 16];
void __attribute__((used)) Main(int *sp) {
    char **av = (char **)(sp + 1); static Case c; State s; unsigned n = 0;
    Sys(125, (long)Go & ~4095, 8192, 7, 0, 0, 0);                         /* mprotect: Go keeps its words beside itself */
    Sys(192, DATA, 0x20000, 7, 0x32, -1, 0);                              /* mmap */
    int in = Sys(5, (long)av[1], 0, 0, 0, 0, 0), to = Sys(5, (long)av[2], 01101, 0644, 0, 0, 0);
    while(Sys(3, in, (long)&c, sizeof(c), 0, 0, 0) == sizeof(c)) {
        Put(&c, (uint32_t)Out);
        Sys(0xF0002, CODE, CODE + 0x200, 0, 0, 0, 0);
        for(int k = 0; k < SETS; k++) {
            Make(&c, &s); c.seed = rnd; Go(&s);
            s.flags &= 0xF80F0000; s.fflags &= 0xF0000000; s.sum = Sum();
            memcpy(out + n, &s, sizeof(s)); n += sizeof(s);
            if(n + sizeof(s) > sizeof(out)) { Sys(4, to, (long)out, n, 0, 0, 0); n = 0; }
        }
    }
    Sys(4, to, (long)out, n, 0, 0, 0); Sys(248, 0, 0, 0, 0, 0, 0);
}
asm(".text\n.arm\n.balign 4\n.global _start\n.type _start, %function\n_start: mov r0, sp\n bic sp, sp, #7\n bl Main\n.thumb\n");
#else
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "arm.h"
volatile int ArmStop; volatile uint32_t ArmInterrupts; static ArmCode ready; static int loose; static uint32_t special[32];
void ArmStopped(Arm *a) { (void)a; }
int ArmCall(Arm *a, uint32_t t) { (void)a; (void)t; return ARM_ENDED; }
uint32_t ArmPlace(uint32_t a, int write) { (void)write; return a; }
const ArmCode *ArmFind(uint32_t a) { return !loose && a - ready.base < ready.size ? &ready : NULL; }
uint32_t ArmSpecial(int reg, int write, uint32_t v) { if(write) special[reg & 31] = v; return reg == 5 ? 0 : special[reg & 31]; }
int main(int argc, char **argv) {
    static char room[65536]; static Case c; State s; Arm a; long bad = 0, n = 0;
    FILE *in = fopen(argv[1], "rb"), *to = fopen(argv[2], "wb");
    loose = argc > 3 && !strcmp(argv[3], "loose");
    int pc = ArmFused(argc > 3 && !strcmp(argv[3], "own"));
    if(!in || !to || VirtualAlloc((void *)DATA, 0x20000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) != (void *)DATA) { puts("no room at 30000000"); return 1; }
    while(fread(&c, sizeof(c), 1, in) == 1) {
        Put(&c, ARM_RETURN);
        if(ArmRoom(CODE, 0x104) > sizeof(room)) return 1;
        ArmReady(&ready, CODE, 0x104, room);
        for(int k = 0; k < SETS; k++, n++) {
            Make(&c, &s); c.seed = rnd;
            memset(&a, 0, sizeof(a)); memcpy(a.r, s.r, 60); memcpy(a.f.q, s.d, 128); a.limit = DATA;
            a.nz = s.flags >> 30 & 1 ? 0 : s.flags >> 31 ? 0x80000000u : 1; a.c = s.flags >> 29 & 1; a.v = s.flags >> 28 & 1; a.q = s.flags >> 27 & 1; a.ge = s.flags >> 16 & 15;
            a.fnz = 1;
            int e = ArmRun(&a, loose ? NULL : &ready, CODE | 1);
            if(e != ARM_DONE) { if(bad++ < 10) printf("stopped (%d) at %X: %08X\n", e, a.pc, a.word); a.r[0] = 0xDEADDEAD; }
            memcpy(s.r, a.r, 60); memcpy(s.d, a.f.q, 128); s.sum = Sum();
            s.flags = (a.nz & 0x80000000u) | (uint32_t)!a.nz << 30 | a.c << 29 | a.v << 28 | a.q << 27 | a.ge << 16;
            s.fflags = (a.fnz & 0x80000000u) | (uint32_t)!a.fnz << 30 | a.fc << 29 | a.fv << 28;
            fwrite(&s, sizeof(s), 1, to);
        }
    }
    printf("%ld runs, %ld stopped, multiply-add %s\n", n, bad, pc ? "by the PC" : "by arm.c");
    return 0;
}
#endif
