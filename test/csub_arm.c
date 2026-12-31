/* csub_arm.c: the CSUBs of csub.py. It is built twice, position-independent, by arm-none-eabi-gcc: for a CMM2 (Cortex-M7, floats in the FPU's registers) and as a
   PicoMite's (Cortex-M0+, floats in R0 to R3). Each routine puts what it finds in r[], where the BASIC program compares it with what MMBasic itself says. */
#include <stdint.h>
typedef long long I; typedef uint32_t U;
#define VTOR (*(volatile U *)0xE000ED08)
#ifdef __ARM_FP
#include "ARMCFunctions.h"
#undef memcpy
#undef sin
#undef cos
#define TABLE ((U *)((U *)VTOR)[8])
#else
#define TABLE ((U *)((U *)VTOR)[7])
#endif
#define F(ret, off, ...) ((ret (*)(__VA_ARGS__))TABLE[(off) / 4])       /* a function, by the place that CallTable.h gives */
#define FV(ret, off, ...) (*(ret (**)(__VA_ARGS__))TABLE[(off) / 4])    /* one that is held in a variable */
#define D(type, off) (*(type *)TABLE[(off) / 4])                        /* a variable */
#define ERROR F(void, 0x58, const char *)
#define PRINT F(void, 0x20, const char *)
#define RAM ((volatile U *)TABLE[0x7c / 4])

/* ---- the table's functions and variables, but for the floats' (CMM2V1.5/tests/cmm2/csubabi.bas has those) ---- */
void table(I *r, char *s, char *out, char *num) {
    char t[64]; int vars = r[0];                /* (how many MMBasic may have) */
    r[0] = F(int, 0xc8, int, int)(-17, 5); r[1] = F(int, 0x13c, int, int)(-17, 5); r[2] = F(int, 0xc8, int, int)(-17, 0); r[3] = F(int, 0x13c, int, int)(-17, 0);
    r[4] = F(I, 0x140, I, I)(-123456789012ll, 1000); r[5] = F(I, 0x144, I, I)(-123456789012ll, 1000); r[6] = F(I, 0x148, I, I)(-123456789012ll, 1000); r[7] = F(I, 0x144, I, I)(5, 0);
    r[8] = F(I, 0x14c, I, int)(-3, 33); r[9] = F(I, 0x150, I, int)(-123456789012ll, 9); r[10] = F(I, 0x154, I, int)(-123456789012ll, 9);
    F(void *, 0x158, void *, const void *, U)(t, s, 32); r[11] = F(int, 0x174, char *, char *)(t, s);
    F(void *, 0x15c, void *, int, U)(t + 1, 'x', 3); r[12] = t[1] == 'x' && t[3] == 'x'; r[13] = F(int, 0x174, char *, char *)(t, s);
    r[14] = F(void *, 0x160, void *, const void *, U)(t + 1, t, 8) == (void *)(t + 1); r[15] = t[1] == s[0];
    F(char *, 0x178, char *, const char *, int)(t, s, 3); F(void, 0x16c, char *, char *)(out, t);          /* Left$, Mstrcpy */
    F(char *, 0x17c, char *, const char *, int)(t, s, 2); F(void, 0x170, char *, char *)(out, t);          /* Right$, Mstrcat */
    F(char *, 0x180, char *, const char *, int)(t, s, 1); F(void, 0x170, char *, char *)(out, t);          /* UCase$ */
    F(char *, 0x184, char *, const char *, int, int)(t, s, 2, 3); F(void, 0x170, char *, char *)(out, t);  /* Mid$ */
    F(char *, 0x188, char *, int)(t, 'z'); F(void, 0x170, char *, char *)(out, t);
    F(char *, 0x18c, char *, int, int)(t, '-', 4); F(void, 0x170, char *, char *)(out, t);
    r[16] = F(int, 0x190, const char *, const char *, int)(s, t, 1); t[0] = 1; t[1] = s[4]; r[17] = F(int, 0x190, const char *, const char *, int)(s, t, 1);
    F(void, 0x24, char *, I, U)(t, -123456789012ll, 10); F(char *, 0x168, char *)(t); F(void, 0x16c, char *, char *)(num, t);          /* IntToStr, CtoM */
    { double f; I i; r[18] = F(int, 0x1a8, const char *, double *, I *)(num, &f, &i); r[19] = i; }
    F(void, 0x1ac, I)(5000);
    r[20] = D(int, 0x4c); r[21] = D(int, 0x50); r[22] = D(int, 0x64); r[23] = TABLE[0x8c / 4]; r[24] = D(U, 0xdc); r[25] = D(int, 0x1b0); r[26] = D(int, 0x1b4); r[27] = D(U, 0x5c);
    { U *font = (U *)TABLE[0x44 / 4]; r[28] = *(unsigned char *)font[0]; r[29] = ((unsigned char *)font[0])[1]; }
    { U *rec = (U *)TABLE[0x60 / 4]; r[30] = 0;             /* the variable called marker%, among the records */
      for(int i = 0; i < vars; i++) { char *p = (char *)rec[i]; if(p && p[0] == 'M' && p[1] == 'A' && p[2] == 'R' && p[3] == 'K' && p[4] == 'E' && p[5] == 'R') r[30] = *(I *)(p + 56); } }
    { char *m = F(void *, 0x2c, int)(1000); r[31] = m[0] == 0 && m[999] == 0; m[999] = 1; F(void, 0x34, void *)(m); m = F(void *, 0x30, int)(200); r[32] = m[199] == 0; }
    { unsigned long long a = F(unsigned long long, 0x9c, void)(); F(void, 0x00, unsigned long long)(3000); r[33] = F(unsigned long long, 0x9c, void)() - a; }
    r[34] = D(U, 0xe0) | D(U, 0xe4) | D(U, 0xe8); r[35] = D(int, 0x48); r[36] = F(int, 0x14, int)(1000); r[37] = F(int, 0x08, void)();
    FV(void, 0xc4, uint16_t, uint16_t)(1, 2); F(void, 0xf0, void)(); F(void, 0x28, void)(); F(void, 0x1bc, int, int)(3, 1);
}
void draws(I *dummy) {
    static const unsigned char dots[8] = {0x80, 0x01, 0xFF, 0x00, 0x18, 0x18, 0x00, 0x81}; char px[4 * 4 * 3];
    FV(void, 0x38, int, int, int, int, int)(410, 10, 429, 19, 0xFF0000);                     /* DrawRectangle */
    FV(void, 0x3c, int, int, int, int, int, int, int, const unsigned char *)(440, 10, 8, 8, 2, 0x00FF00, 0x0000FF, dots);
    F(void, 0x40, int, int, int, int, int, int)(410, 40, 460, 40, 1, 0xFFFFFF);              /* DrawLine */
    F(void, 0x98, int, int, int, int, int, int, int, int)(500, 10, 500, 40, 530, 40, 0xFFFF00, 0x00FFFF);
    FV(void, 0xec, int, int, int)(405, 5, 0xFF00FF);                                         /* DrawPixel */
    FV(void, 0x6c, int, int, int, int, char *)(410, 10, 413, 13, px); FV(void, 0x68, int, int, int, int, char *)(600, 10, 603, 13, px);      /* ReadBuffer, DrawBuffer */
    PRINT("printed\r\n"); F(void, 0x04, char)('c'); F(void, 0x04, char)('\r'); F(void, 0x04, char)('\n');
}
I sixteen(I *a, I *b, I *c, I *d, I *e, I *f, I *g, I *h, I *i, I *j, I *k, I *l, I *m, I *n, I *o, I *p) {
    *a = *a + 2 * *b + 3 * *c + 4 * *d + 5 * *e + 6 * *f + 7 * *g + 8 * *h + 9 * *i + 10 * *j + 11 * *k + 12 * *l + 13 * *m + 14 * *n + 15 * *o + 16 * *p; return 0;
}
/* ---- memory and registers ---- */
void probe(I *r) {
    volatile U *z = (U *)0x100, *fl = (U *)0x08000000; int n = 0;
    r[0] = z[0]; z[0] = 0x12345678; z[1] = 9; r[1] = z[0]; z[0] = 0; z[1] = 0;
    for(U i = 0; i < 0x200000 / 4; i += 0x3FF) fl[i] = 0x5A5A5A5A;                           /* the whole flash: nothing may come of it */
    for(U i = 0x1F0000 / 4; i < 0x200000 / 4; i++) if(fl[i] == 0x5A5A5A5A) n++;
    r[2] = n;
    U a = *(volatile U *)0xE0001004; for(volatile int i = 0; i < 3000; i++) {} r[3] = *(volatile U *)0xE0001004 - a;
    r[4] = *(volatile U *)0xE0001004 != a; r[5] = VTOR;
}
#define REG(a) (*(volatile U *)(a))
void chip(I *r) {                                                          /* the registers that a CSUB uses itself */
    U a, n = 0;
    REG(0x52001034) = 2; REG(0x52001038) = 0xF800; REG(0x5200103C) = D(U, 0xdc) + (20 * 800 + 700) * 2; REG(0x52001040) = 800 - 16; REG(0x52001044) = 16 << 16 | 4;
    REG(0x52001000) = 3 << 16 | 1; while(REG(0x52001000) & 1) if(++n > 100000000) break;          /* DMA2D: 16 x 4 dots of red */
    r[0] = n <= 100000000; r[1] = REG(0x52001004) >> 1 & 1; REG(0x52001008) = 0x3F; r[2] = REG(0x52001004) >> 1 & 1;
    a = REG(0x50001044) & 0xFFFF; n = 0; while((REG(0x50001044) & 0xFFFF) == a) if(++n > 100000000) break;   /* LTDC: the beam goes on */
    r[3] = n <= 100000000;
    while(!(REG(0x48021804) & 1)) {}
    a = REG(0x48021808); while(!(REG(0x48021804) & 1)) {} r[4] = a != REG(0x48021808);           /* the random numbers */
    r[5] = REG(0xE000ED00) >> 4 & 0xFFF; a = REG(0x58020010); r[6] = REG(0xE000E018) < 0x1000000;
}
/* ---- an interrupt each millisecond ---- */
static void isr(void) { RAM[1]++; if(RAM[2]) { volatile U *p = (U *)RAM[2]; (*p)++; } if(RAM[1] == RAM[3]) FV(void, 0x38, int, int, int, int, int)(700, 100, 709, 109, 0x00FF00); }
static __attribute__((naked)) void small(void) { __asm volatile("ldr r0, [pc, #8]\n ldr r1, [r0]\n add r1, #1\n str r1, [r0]\n bx lr\n nop\n .word 0\n"); }
static void isrwild(void) { *(volatile U *)0x70000000 = 1; }
static void isrloop(void) { for(;;) RAM[1]++; }
static void isrerror(void) { ERROR("from the handler"); }
static void isrsub(void) { static const char name[] = "tick\0"; F(void, 0x74, const char *)(name); }
void every(I *kind, I *count) {
    volatile U *ram = RAM; int k = *kind; U f = k == 1 ? (U)isr : k == 3 ? (U)isrwild : k == 4 ? (U)isrloop : k == 5 ? (U)isrerror : (U)isrsub;       /* (no table of addresses: nothing puts them right) */
    D(U, 0x78) = 0;
    ram[1] = 0; ram[2] = (U)count; ram[3] = 50;
    if(k == 2) {                                                      /* a handler in RAM, as Peter's programs copy theirs */
        uint16_t *from = (uint16_t *)((U)small & ~1u), *to = (uint16_t *)(ram + 8);
        for(int i = 0; i < 8; i++) to[i] = from[i];
        ram[11] = (U)count;
        __asm volatile("dsb\n isb");
        D(U, 0x78) = (U)to | 1;
    } else if(k) D(U, 0x78) = f;
}
/* ---- what goes wrong ---- */
static int __attribute__((noinline)) deep(int n) { volatile int a[200]; a[n % 200] = n; return deep(n + 1) + a[n % 200]; }
void wrong(I *kind) {
    switch(*kind) {
        case 1: __asm volatile("udf #1"); break;
        case 2: *(volatile U *)0x12345678; break;
        case 3: *(volatile U *)0x70000004 = 1; break;
        case 4: deep(0); break;
        case 5: ((void (*)(void))0x20000100)(); break;
        case 6: ERROR("said by the CSUB"); break;
        case 7: for(volatile U *p = (U *)0xD8000000; ; p += 1024) *p = 1;
        case 8: ((void (*)(void))0xF7FFFFF1)(); break;
        case 9: ((void (*)(void))(TABLE[0] + 8 * 120))(); break;
#ifdef __ARM_FP
        case 10: __asm volatile(".short 0xEEB2, 0x0A40"); break;          /* half-precision */
#endif
    }
}
void forever(I *n) { for(;;) (*(volatile I *)n)++; }
void quiet(I *kind, I *n) { __asm volatile("cpsid i"); if(*kind == 1) for(;;) (*(volatile I *)n)++; if(*kind == 2) __asm volatile("udf #2"); }     /* interrupts off, and never on again */
/* ---- BASIC from a CSUB, and threads ---- */
void callback(I *depth, char *name) { char t[32]; int n = name[0]; for(int i = 0; i < n; i++) t[i] = name[i + 1]; t[n] = t[n + 1] = 0; (*depth)++; F(void, 0x74, char *)(t); (*depth)--; }
void turns(I *n, I *count) { volatile I mine = 0; for(int i = 0; i < *n; i++) { mine += i; (*count)++; F(void, 0x1c0, void)(); } if(mine != *n * (*n - 1) / 2) *count = -1; }
/* ---- a drawing function of its own ---- */
static void lines(int x1, int y1, int x2, int y2, int c) { for(int y = y1; y <= y2; y++) for(int x = x1; x <= x2; x++) FV(void, 0xec, int, int, int)(x, y, y & 1 ? c : 0x0000FF); }
void take(I *on, I *was) { U *v = (U *)TABLE[0x38 / 4]; if(*on) { *was = *v; *v = (U)lines; } else *v = *was; }
/* ---- how fast ---- */
void work(I *n, I *out, double *x) { U a = 1, b = 0; for(U i = 0; i < (U)*n; i++) { a = a * 1664525 + 1013904223; b ^= a >> 7; if(a & 4) b += i; } *out = a ^ b;
#ifdef __ARM_FP
    double y = *x; for(U i = 0; i < (U)*n / 10; i++) y = y * 0.999 + 0.5 / (1 + y); *x = y;
#endif
}
#ifdef __ARM_FP
/* ---- the older table, by its header ---- */
void old(I *r, char *s, MMFLOAT *f) {
    char t[40]; char px[4 * 4 * 3]; int vars = r[0];
    r[0] = HRes; r[1] = VRes; r[2] = varcnt; r[3] = (U)Vector_Option; r[4] = WritePageAddress; r[5] = *(int *)Vector_VideoColour; r[6] = (U)*ProgFlash; r[7] = GetPageAddress(0);
    IntToStr(t, -98765432109ll, 10); { int n = 0; while(t[n]) { s[n + 1] = t[n]; n++; } s[0] = n; }
    f[0] = IntToFloat(-98765432109ll); r[8] = FloatToInt(1234.6); f[1] = ((MMFLOAT (*)(MMFLOAT))Vector_Sine)(0.5); r[9] = ((int (*)(int))Vector_Map)(0x92);
    FloatToStr(t, 2.5, 0, 4, ' '); r[10] = t[0] * 65536 + t[1] * 256 + t[2];
    r[11] = 0; for(int i = 0; i < vars; i++) { char *p = (char *)slotrec[i]->name; if(p[0] == 'M' && p[1] == 'A' && p[2] == 'R' && p[3] == 'K' && p[4] == 'E' && p[5] == 'R') r[11] = slotrec[i]->val.i; }
    DrawRectangle(410, 10, 429, 19, 0xFF0000); DrawLine(410, 40, 460, 40, 1, 0xFFFFFF); DrawCircle(500, 100, 10, 1, 0x00FF00, 0x00FF00, 1.0); DrawTriangle(550, 10, 550, 40, 580, 40, 0xFFFF00, 0x00FFFF);
    DrawPixel(405, 5, 0xFF00FF); ReadBuffer(410, 10, 413, 13, px); DrawBuffer(600, 10, 603, 13, px); MoveBufferFast(410, 10, 620, 60, 20, 10, 0);
    ((void (*)(void *, const void *, int))Vector_mycopysafe)(t, s, 8); r[12] = t[1] == s[1] && t[7] == s[7];
    unsigned long long a = ((unsigned long long (*)(void))Vector_Timer)(), b = ((unsigned long long (*)(void))Vector_FastTimer)(); uSec(2000);
    r[13] = ((unsigned long long (*)(void))Vector_Timer)() - a; r[14] = ((unsigned long long (*)(void))Vector_FastTimer)() - b; r[15] = *(U *)Vector_TicksPerUsec;
    MMPrintString("old\r\n"); RoutineChecks(); CSubYield(); { char *m = GetMemory(100); r[16] = m[99]; FreeMemory(m); }
    r[17] = ((U)CFuncRam) != 0 && (U)&CFuncmSec != 0;
}
#endif
