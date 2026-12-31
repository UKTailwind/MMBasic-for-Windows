/* csub.c: a CSUB's machine code run by arm.c's interpreter, in place of the CMM2's CallCFunction() jumping into it.

   What a CSUB finds is what it finds on a CMM2: its arguments' addresses in R0 to R3 and on its stack, the memory, the registers (hw.c), and MMBasic's functions
   and variables in the three tables of Src/CFunctions.c. The tables here are of 4-byte entries: an address, or, for a function, a number above ARM_CALLS: to jump
   there is to call the function of MMBasic for Windows (ArmCall), whose arguments are where ARM's rules put them: the signatures below say what they are.

   A CSUB is made ready when it is first called, and again if its code has changed. A handler that a CSUB leaves behind (CFuncmSec) runs in the interrupts' thread
   while MMBasic's is stopped, anywhere: nothing is allocated for it, and code that is not ready by then (a copy in CFuncRam) is made ready as it runs. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "MMBasic_Includes.h"
#include "Hardware_Includes.h"
#include "ltdc.h"
#include "os.h"
#include "hw.h"
#include "arm.h"
extern const void *const CallTable[], *const CallTableP[];
extern unsigned int CFuncmSec, CFuncInt1, CFuncInt2, CFuncInt3, CFuncInt4;
extern volatile uint32_t WinInISR;
#ifdef __linux__                                /* whole numbers and floats have registers of their own there */
uint64_t WinCallAny(void *fn, const uint64_t *arg, const uint64_t *farg, uint64_t *f0);           /* lin/cpu_*.S: 12 whole numbers and 8 floats */
#else
uint64_t WinCallAny(void *fn, const uint64_t *arg, uint64_t *xmm0);          /* cpu.S: 12 numbers, the first four in both kinds of register */
#endif
volatile int ArmStop; volatile uint32_t ArmInterrupts;

/* ---- what each entry is. A function: what it returns, a colon, its arguments: v nothing, i 32 bits, q 64 bits, d a double, f a single,
   0 not there: 0, . any more. * before it: the entry is the address of a variable that holds the function's; c, of one that a CSUB cannot change;
   =: a variable or an array; F, r, R: arrays whose elements have 8 bytes here (ArmPlace) ---- */
static const char *const Old[] = {              /* CallTable, at 080002A0: ARMCFunctions.h */
    "v:i", "v:i", "i:", "v:iii", "v:iq", "q:i", "v:ii", "i:i", "v:i", "v:iqi", "v:", "i:i", "i:i", "v:i",         /* uSec ... FreeMemory */
    "*v:iiiii", "*v:iiiiiiii", "v:iiiiii", "F", "=", "=", "=", "v:", "v:i.", "=", "r", "=",                        /* DrawRectangle ... varcnt */
    "*v:iiiii0", "*v:iiiii", "v:idiii", "v:i", "=", "=", "*v:ii", "*v:ii", "*v:i", "*v:iiiii", "*v:iiiii", "v:iiiiiii",        /* DrawBuffer ... MoveBuffer */
    "v:iii", "v:", "i:i", "v:iii", "d:q", "q:d", "=", "=", "=", "q:", "=", "=", "q:", "=", "i:i", "d:d", "=",       /* DrawPixel ... VideoColour */
    "v:iiiiiid", "v:iiiiiiii", "v:"};
static const struct { const char *name, *is; } New[] = {        /* CallTableP and CallTablePS: Inc/CallTable.h */
    {"uSecP", "v:q"}, {"putConsole", "v:i"}, {"getConsole", "i:"}, {"ExtCfg", "v:iii"}, {"ExtSetP", "v:ii"}, {"ExtInpP", "i:i"}, {"PinSetBit", "v:ii"}, {"PinRead", "i:i"},
    {"MMPrintString", "v:i"}, {"IntToStr", "v:iqi"}, {"CheckAbort", "v:"}, {"GetMemory", "i:i"}, {"GetTempMemory", "i:i"}, {"FreeMemory", "v:i"}, {"&DrawRectangle", "*v:iiiii"},
    {"&DrawBitmap", "*v:iiiiiiii"}, {"DrawLine", "v:iiiiii"}, {"FontTable", "F"}, {"&ExtCurrentConfig", "="}, {"&HRes", "="}, {"&VRes", "="}, {"SoftReset", "v:"}, {"error", "v:i."},
    {"&ProgMemory", "="}, {"SLOTRECBASE", "R"}, {"&varcnt", "="}, {"&DrawBufferP", "cv:iiiii"}, {"&ReadBuffer", "*v:iiiii"}, {"FloatToStr", "v:idiii"}, {"CallExecuteProgram", "v:i"},
    {"&CFuncmSec", "="}, {"CFuncRam", "="}, {"&ScrollLCD", "*v:ii"}, {"IntToFloat", "d:q"}, {"FloatToInt64", "q:d"}, {"&Option", "="}, {"sin", "d:d"}, {"DrawCircle", "v:iiiiiid"},
    {"DrawTriangle", "v:iiiiiiii"}, {"timer", "q:"}, {"FMul", "d:dd"}, {"FAdd", "d:dd"}, {"FSub", "d:dd"}, {"FDiv", "d:dd"}, {"FCmp", "i:dd"}, {"LoadFloat", "d:q"}, {"&CFuncInt1", "="},
    {"&CFuncInt2", "="}, {"&CSubComplete", "="}, {"&AudioOutputP", "cv:ii"}, {"IDiv", "i:ii"}, {"&AudioWrapP", "="}, {"&CFuncInt3", "="}, {"&CFuncInt4", "="}, {"PIOExecuteP", "v:iii"},
    {"&WritePageAddressExternal", "="}, {"&NoBuffer", "="}, {"&NoBuffer", "="}, {"&NoBuffer", "="}, {"&DrawPixel", "*v:iii"}, {"NoRefresh", "v:"}, {"cos", "d:d"}, {"sqrt", "d:d"},
    {"atan2", "d:dd"}, {"pow", "d:dd"}, {"SAdd", "f:ff"}, {"SSub", "f:ff"}, {"SMul", "f:ff"}, {"SDiv", "f:ff"}, {"SCmp", "i:ff"}, {"sinf", "f:f"}, {"cosf", "f:f"}, {"sqrtf", "f:f"},
    {"atan2f", "f:ff"}, {"powf", "f:ff"}, {"DtoS", "f:d"}, {"StoD", "d:f"}, {"StoI", "q:f"}, {"ItoS", "f:q"}, {"IMod", "i:ii"}, {"LMul", "q:qq"}, {"LDiv", "q:qq"}, {"LMod", "q:qq"},
    {"LShl", "q:qi"}, {"LAsr", "q:qi"}, {"LLsr", "q:qi"}, {"memcpy", "i:iii"}, {"memset", "i:iii"}, {"memmove", "i:iii"}, {"MtoC", "i:i"}, {"CtoM", "i:i"}, {"Mstrcpy", "v:ii"},
    {"Mstrcat", "v:ii"}, {"Mstrcmp", "i:ii"}, {"StrLeft", "i:iii"}, {"StrRight", "i:iii"}, {"StrCase", "i:iii"}, {"StrMid", "i:iiii"}, {"StrChar", "i:ii"}, {"StrFill", "i:iii"},
    {"StrInstr", "i:iii"}, {"StrFormat", "i:idqiiii"}, {"TimerVal", "d:"}, {"RndVal", "d:"}, {"log", "d:d"}, {"tan", "d:d"}, {"StrVal", "i:iii"}, {"TimerSet", "v:q"}, {"&gui_fcolour", "="},
    {"&gui_bcolour", "="}, {"PinVal", "d:i"}, {"PinPut", "v:ii"}, {"CSubYield", "v:"}};
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define CT(f) + 1
#define CTF(f) + 1
_Static_assert(COUNT(New) == 0
#include "CallTable.h"
    , "Inc/CallTable.h has changed: New[] above needs its new entries' signatures (test/csub.py checks the names)");
_Static_assert(COUNT(Old) == CSUB_OLD_SLOTS, "CallTable of Src/CFunctions.c has changed (tools/patches.py checks its length there)");
#undef CT
#undef CTF
#define CT(f) #f,
#define CTF(f) #f,
static const char *const Names[] = {
#include "CallTable.h"
};

/* ---- the tables that a CSUB reads ---- */
enum { OLD, HARD, SOFT };                       /* CallTable; CallTableP, floats in the FPU's registers; CallTablePS, floats in R0 to R3 */
typedef struct { void *fn; uint8_t kind, ret, n, plain, isr; char arg[12]; } Slot;      /* plain: of doubles alone, 1 or 2; isr, in an interrupt: 1 passed over, 2 an error */
static Slot Slots[3][128]; static uint32_t Table[3][128];
#define CALL(t, k) (0xF8000000u | (uint32_t)(t) << 10 | (uint32_t)(k) << 3 | 1)
#define RECORDS 0xF9000000u                     /* slotrec and FontTable as arrays of 4-byte elements */
#define FONTS 0xF9100000u
static uint32_t RecordsAt = RECORDS;
static uint8_t Low[0x10000 + 8]; static uint32_t Front[256 + 2]; static uint64_t Sink;      /* the RAM at address 0; the flash's first words: the vectors and CallTable; where a write to the flash goes */
#define OLD_AT 0x2A0

/* a CSUB may put a routine of its own in a variable that holds a drawing function: MMBasic then calls it, through one of these */
static struct { void **var, *here, *was; uint32_t arm; } Taken[10];
static uint32_t Cell[64]; static struct { uint32_t is; int8_t taken; } CellOf[64]; static int Cells;
static uint64_t Go(uint32_t to, const uint32_t *arg, int n, const char *who);
#define TAKE(k, ...) { uint32_t v[] = {__VA_ARGS__}; Go(Taken[k].arm, v, sizeof(v) / 4, NULL); }
#define P(p) (uint32_t)(uintptr_t)(p)
static void Rectangle(int a, int b, int c, int d, int e) TAKE(0, a, b, c, d, e)
static void Bitmap(int a, int b, int c, int d, int e, int f, int g, unsigned char *h) TAKE(1, a, b, c, d, e, f, g, P(h))
static void Buffer(int a, int b, int c, int d, char *e, int skip) TAKE(2, a, b, c, d, P(e), skip)
static void Read(int a, int b, int c, int d, char *e) TAKE(3, a, b, c, d, P(e))
static void Scroll(int a, int b) TAKE(4, a, b)
static void ScrollV(int a, int b) TAKE(5, a, b)
static void ScrollH(int a) TAKE(6, a)
static void BufferFast(int a, int b, int c, int d, char *e) TAKE(7, a, b, c, d, P(e))
static void ReadFast(int a, int b, int c, int d, char *e) TAKE(8, a, b, c, d, P(e))
static void Pixel(int a, int b, int c) TAKE(9, a, b, c)
static void CellsIn(void) {                     /* the variables as they are now */
    for(int i = 0; i < Cells; i++) { int k = CellOf[i].taken; Cell[i] = k >= 0 && Taken[k].arm && *Taken[k].var == Taken[k].here ? Taken[k].arm : CellOf[i].is; }
}
static void CellsOut(void) {                    /* what the CSUB has put there */
    for(int i = 0; i < Cells; i++) {
        int k = CellOf[i].taken; uint32_t old = k >= 0 && Taken[k].arm && *Taken[k].var == Taken[k].here ? Taken[k].arm : CellOf[i].is;
        if(Cell[i] == old) continue;
        if(k >= 0 && Cell[i] == CellOf[i].is) *Taken[k].var = Taken[k].was, Taken[k].arm = 0;
        else if(k >= 0) { if(*Taken[k].var != Taken[k].here) Taken[k].was = *Taken[k].var; Taken[k].arm = Cell[i]; *Taken[k].var = Taken[k].here; }
        CellsIn();                              /* (the other tables' too) */
    }
}

static void Add(int t, int k, const char *is, const void *at) {
    Slot *s = &Slots[t][k]; const char *p = is; uint32_t *w = &Table[t][k];
    s->fn = (void *)(uintptr_t)at; s->kind = strchr("*c=FrR", *p) ? *p++ : 'f';
    *w = s->kind == 'F' ? FONTS : s->kind == 'R' ? RECORDS : s->kind == 'r' ? P(&RecordsAt) : P(at);
    if(!strchr("*cf", s->kind)) return;
    s->ret = *p; p += 2;
    for(s->n = 0; *p; ) s->arg[s->n++] = *p++;
    if(s->ret == 'd' && (!strcmp(is, "d:d") || !strcmp(is, "d:dd"))) s->plain = s->n;
    const void *f = at;
    s->isr = f == (void *)CheckAbort || f == CallTable[39] ? 1 : f == (void *)error || f == (void *)getConsole || f == CallTable[29] || f == (void *)CSubYield || f == (void *)SoftReset ? 2 : 0;
    *w = CALL(t, k);
    if(s->kind != 'f') {
        int c = Cells++;
        CellOf[c].is = CALL(t, k); CellOf[c].taken = -1; *w = P(&Cell[c]);
        for(int i = 0; i < (int)COUNT(Taken) && s->kind == '*'; i++) if((void *)Taken[i].var == at) CellOf[c].taken = i;
    }
}
static void Tables(void) {
    static void *const v[][2] = {{&DrawRectangle, Rectangle}, {&DrawBitmap, Bitmap}, {&DrawBuffer, Buffer}, {&ReadBuffer, Read}, {&ScrollLCD, Scroll}, {&ScrollBufferV, ScrollV},
        {&ScrollBufferH, ScrollH}, {&DrawBufferFast, BufferFast}, {&ReadBufferFast, ReadFast}, {&DrawPixel, Pixel}};
    Cells = 0;
    for(unsigned i = 0; i < COUNT(v); i++) { Taken[i].var = v[i][0]; Taken[i].here = v[i][1]; Taken[i].arm = 0; }
    for(unsigned k = 0; k < COUNT(Old); k++) Add(OLD, k, Old[k], CallTable[k]);
    for(unsigned k = 0; k < COUNT(New); k++) { Add(HARD, k, New[k].is, CallTableP[k]); Add(SOFT, k, New[k].is, CallTableP[k]); }
    for(unsigned k = 0; k < COUNT(New); k++) if(strcmp(Names[k], New[k].name)) OsLog("fault: entry %u of CallTable.h is %s, here it is %s", k, Names[k], New[k].name);    /* (test/csub.py looks) */
    memcpy(Front, (void *)0x08000000, 1024);
    memcpy(Front + OLD_AT / 4, Table[OLD], COUNT(Old) * 4);
    Front[7] = P(Table[SOFT]); Front[8] = P(Table[HARD]);
    CellsIn();
}
uint32_t WinCallTable(int soft) { return P(Table[soft ? SOFT : HARD]); }                    /* MM.INFO(CALLTABLE) */

/* ---- the CSUBs that are ready ---- */
typedef struct Ready { ArmCode c; const char *who; uint8_t *copy; struct Ready *next, *gone; } Ready;
static Ready *volatile First; static Ready *Gone[2];        /* (an interrupt may look at the list at any time: one is put in, or taken out, by one write) */
const ArmCode *ArmFind(uint32_t a) { for(Ready *r = First; r; r = r->next) if(a - r->c.base < r->c.size) return &r->c; return NULL; }
static void Drop(uint32_t base, uint32_t size) {            /* those that lie there */
    for(Ready *volatile *p = &First; *p; ) {
        Ready *r = *p;
        if(r->c.base < base + size && base < r->c.base + r->c.size) { *p = r->next; r->gone = Gone[0]; Gone[0] = r; } else p = (Ready *volatile *)&r->next;
    }
}
void WinCSubNew(void) {                         /* another program, or the same one again (ClearRuntime, PrepareProgram) */
    WinPrimask++;                               /* (no reset in the middle of free) */
    for(Ready *r = Gone[1], *n; r; r = n) { n = r->gone; free(r); }
    WinPrimask--;
    Gone[1] = Gone[0]; Gone[0] = NULL;          /* (freed the next time: a CSUB may be on its way through one of them) */
    Drop(0, 0xFFFFFFFF);
    for(unsigned i = 0; i < COUNT(Taken); i++) if(Taken[i].arm) { if(*Taken[i].var == Taken[i].here) *Taken[i].var = Taken[i].was; Taken[i].arm = 0; }
}
static const ArmCode *Prepare(uint32_t base, uint32_t size, const char *who) {
    Ready *r; uint32_t room;
    for(r = First; r; r = r->next) if(r->c.base == base && r->c.size == (size & ~1u)) { r->who = who; if(!memcmp(r->copy, (void *)(uintptr_t)base, size)) return &r->c; break; }
    room = ArmRoom(base, size);
    WinPrimask++;
    r = malloc(sizeof(Ready) + room + size);
    WinPrimask--;
    if(!r) error("Not enough memory");
    ArmReady(&r->c, base, size, r + 1);
    r->who = who; r->copy = (uint8_t *)(r + 1) + room; memcpy(r->copy, (void *)(uintptr_t)base, size);
    Drop(base, size);
    r->next = First; __atomic_signal_fence(__ATOMIC_SEQ_CST); First = r;
    return &r->c;
}

/* ---- what stops one: an error in the BASIC program. In an interrupt it ends the handler, and MMBasic's own thread gives the error (WinCSubCheck) ---- */
static Arm *volatile Running[2]; static WinJmp Back; static uint64_t Since; static char Text[2][300], Later[300]; static volatile int IsLater, Isr;
static void __attribute__((noreturn)) Fail(char *text) {
    int isr = WinInISR != 0;
    Running[isr] = NULL;
    if(isr) {
        if(text != Later) snprintf(Later, sizeof(Later), "%s", text);
        IsLater = 1; WinPrimask = 0; CFuncmSec = CFuncInt1 = CFuncInt2 = CFuncInt3 = CFuncInt4 = 0;
        WinLongjmp(&Back, 1);
    }
    error("$", text);
    for(;;) {}
}
static void What(Arm *a, char *t, const char *fmt, ...) {            /* "CSUB name at &H1A4: ..." */
    const char *who = a->who; Ready *r; va_list ap; int n = sprintf(t, "CSUB");
    for(r = First; r && a->pc - r->c.base >= r->c.size; r = r->next) {}
    if(r) who = r->who;
    if(who) {
        const char *s; int len; char *p = (char *)who + sizeof(CommandToken);
        skipspace(p); NameView(p, &s, &len);
        if(len > 0 && len <= MAXVARLEN) n += sprintf(t + n, " %.*s", len, s);
    }
    if(r) n += sprintf(t + n, " at &H%X: ", a->pc - r->c.base); else n += sprintf(t + n, ", address &H%X: ", a->pc);
    va_start(ap, fmt); vsnprintf(t + n, sizeof(Text[0]) - n, fmt, ap); va_end(ap);
}
static void __attribute__((noreturn, noinline)) Stopped(Arm *a, int why) {
    char *t = Text[WinInISR != 0];
    if(!WinInISR) CurrentLinePtr = (char *)a->line;
    if(why == ARM_UNKNOWN) What(a, t, a->word >> 16 ? "MMBasic for Windows does not know the instruction %08X" : "MMBasic for Windows does not know the instruction %04X", a->word);
    else if(why == ARM_STACK) What(a, t, "its stack is full");
    else What(a, t, "a jump to an address that is no code");
    Fail(t);
}
/* os.c: a load or a store at an address where there is nothing. 1: it was a CSUB's, and WinCSubFaulted() is to follow */
int WinCSubFault(int isr, const unsigned long long *regs, uint32_t at, int write) {
    Arm *a = Running[isr];
    if(!a) return 0;
#ifdef __aarch64__
#define REGISTERS 31
#else
#define REGISTERS 16
#endif
    for(int i = 0; i < REGISTERS; i++) {        /* which instruction: a register has it (arm.c's ip) */
        uint64_t o = regs[i] - (uintptr_t)a->code;
        if(o < (uint64_t)a->count * sizeof(ArmI) && o % sizeof(ArmI) == 0) { a->pc = a->code[o / sizeof(ArmI)].pc; break; }
    }
    What(a, Text[isr], "it %s address &H%X, where there is no memory", write ? "writes to" : "reads", at);
    return 1;
}
void WinCSubFaulted(void) { if(!WinInISR) CurrentLinePtr = (char *)Running[0]->line; Fail(Text[WinInISR != 0]); }
void WinCSubCheck(void) { if(IsLater && !WinInISR) { IsLater = 0; strcpy(Text[0], Later); error("$", Text[0]); } }       /* (CheckAbort) */
void WinErrorFirst(char *msg) {                 /* error(): in an interrupt it is for later; otherwise interrupts are on again, had a CSUB turned them off */
    if(!WinInISR) WinPrimask = 0; else if(Isr) { snprintf(Later, sizeof(Later), "%s", msg); Fail(Later); }
}
static uint64_t Off;                            /* when a CSUB turned the interrupts off */
void ArmStopped(Arm *a) {
    static uint32_t n;
    if(WinInISR) {                              /* an interrupt's code: always looked at, as nothing else runs meanwhile, Ctrl-C neither */
        if(!(++n & 1023) && OsMicros() - Since > 2000000) { What(a, Text[1], "it does not return, in an interrupt"); Fail(Text[1]); }
        return;
    }
    ArmStop = WinPrimask != 0;                  /* (the next tick sets it again) */
    if(WinPrimask && !(++n & 1023) && OsMicros() - Off > 1000000) {      /* off for a second: one tick is let in, or nothing could end an endless loop */
        WinPrimask = 0; OsTickWait(); OsTickWait(); WinPrimask = 1;       /* (the first may be over at once, for a tick long past) */
        Off = OsMicros(); ArmStop = 1;
    }
    if(!MMAbort) return;
    uint32_t mask = WinPrimask;
    Running[0] = NULL; WinPrimask = 0;          /* (it does not come back from a CTRL-C) */
    CheckAbort();
    Running[0] = a; WinPrimask = mask;
}

/* ---- memory that is not simply there ---- */
static volatile int Written;
uint32_t ArmPlace(uint32_t a, int write) {
    switch(a >> 28) {
        case 0:
            if(a < 0x10000) return P(Low) + a;
            if(a - 0x08000000u >= 0x200000) return a;
            if(write) return P(&Sink);          /* (on the chip nothing is written to the flash by a store, and nothing may be in flash.bin) */
            return a - 0x08000000u < 1024 ? P(Front) + (a - 0x08000000u) : a;
        case 4: case 5: case 14: if(write) Written = 1; return WinHw(a);
    }
    if(a - RECORDS < MAXVARS * 4u) return P(&slotrec[(a - RECORDS) / 4]) + (a & 3);         /* (all are below 4 GB: the low halves) */
    if(a - FONTS < FONT_TABLE_SIZE * 4u) return P(&FontTable[(a - FONTS) / 4]) + (a & 3);
    return a;
}
uint32_t ArmSpecial(int reg, int write, uint32_t v) {
    if(reg == 16) {
        if(write) { if(v & 1) { Off = OsMicros(); ArmStop = 1; } WinPrimask = v & 1; }
        return WinPrimask;
    }
    return reg == 5 ? WinInISR : 0;
}

/* ---- a call of one of MMBasic's functions ---- */
static double Nan(double r) { return r != r && *(uint64_t *)&r == 0xFFF8000000000000ull ? __builtin_nan("") : r; }          /* (an ARM's own has no sign) */
static void Native(Arm *a, const Slot *s, int soft) {
    uint64_t v[12] = {0}, x = 0, r; int w = 0, fp = 0; void *fn = s->kind == '*' || s->kind == 'c' ? *(void **)s->fn : s->fn; uint32_t *stack = (uint32_t *)(uintptr_t)a->r[13];
#define WORD(k) ((k) < 4 ? a->r[k] : stack[(k) - 4])
#define PAIR (w = (w + 1) & ~1, w += 2, WORD(w - 2) | (uint64_t)WORD(w - 1) << 32)
    if(s->plain) {
        double d[2] = {0};
        if(soft) { ((uint64_t *)d)[0] = a->r[0] | (uint64_t)a->r[1] << 32; ((uint64_t *)d)[1] = a->r[2] | (uint64_t)a->r[3] << 32; } else memcpy(d, a->f.d, 16);
        d[0] = Nan(s->plain == 1 ? ((double (*)(double))fn)(d[0]) : ((double (*)(double, double))fn)(d[0], d[1]));
        if(soft) memcpy(a->r, d, 8); else a->f.d[0] = d[0];
        return;
    }
    for(int k = 0; k < s->n; k++) switch(s->arg[k]) {
        case 'i': v[k] = WORD(w); w++; break;
        case 'q': v[k] = PAIR; break;
        case 'd': v[k] = soft ? PAIR : a->f.q[fp++]; break;
        case 'f': if(soft) { v[k] = WORD(w); w++; } else v[k] = a->f.w[fp++]; break;
        case '.': for(int j = k; j < 8; j++, w++) v[j] = WORD(w); break;
    }
#ifdef __linux__
    uint64_t g[12] = {0}, f[8] = {0}; int ng = 0, nf = 0;
    for(int k = 0; k < s->n; k++) if(s->arg[k] == 'd' || s->arg[k] == 'f') f[nf++] = v[k]; else if(s->arg[k] == '.') for(int j = k; j < 8; j++) g[ng++] = v[j]; else g[ng++] = v[k];
    r = WinCallAny(fn, g, f, &x);
#else
    r = WinCallAny(fn, v, &x);
#endif
    if(s->ret == 'd') x = *(uint64_t *)&(double){Nan(*(double *)&x)};
    if(s->ret == 'f' && (uint32_t)x == 0xFFC00000u) x = 0x7FC00000u;
    switch(s->ret) {
        case 'i': a->r[0] = (uint32_t)r; break;
        case 'q': a->r[0] = (uint32_t)r; a->r[1] = (uint32_t)(r >> 32); break;
        case 'd': if(soft) { a->r[0] = (uint32_t)x; a->r[1] = (uint32_t)(x >> 32); } else a->f.q[0] = x; break;
        case 'f': if(soft) a->r[0] = (uint32_t)x; else a->f.w[0] = (uint32_t)x; break;
    }
}
int ArmCall(Arm *a, uint32_t t) {
    uint32_t n = (t - (CALL(0, 0) - 1)) >> 3; int isr = WinInISR != 0;
    if(n >= 3 * 128 || (t & 6) || !Slots[n >> 7][n & 127].n + !Slots[n >> 7][n & 127].ret == 2) return ARM_NOTCODE;
    const Slot *s = &Slots[n >> 7][n & 127];
    if(isr && s->isr) {
        if(s->isr == 1) return ARM_DONE;
        a->pc = a->r[14] - 1;
        What(a, Text[1], s->fn == (void *)error ? "%.200s" : "it calls a function that is not for an interrupt", (char *)(uintptr_t)a->r[0]);
        Fail(Text[1]);
    }
    Running[isr] = NULL;                        /* (a fault from here on is MMBasic's own) */
    if(!s->plain) CellsOut();
    Native(a, s, n >> 7 == SOFT);
    if(!s->plain) CellsIn();
    Running[isr] = a;
    return ARM_DONE;
}

/* ---- the runs ---- */
#define ISR_STACK 0x4000
static uint32_t IsrStack[ISR_STACK / 4] __attribute__((aligned(16))), IsrTop;
static uint64_t __attribute__((noinline)) Go(uint32_t to, const uint32_t *arg, int n, const char *who) {
    Arm a; int isr = WinInISR != 0, e; uint32_t mask = WinPrimask, size, base, top = IsrTop, *p;
    memset(&a, 0, sizeof(a)); a.nz = a.fnz = 1; a.who = who; a.line = CurrentLinePtr;
    if(isr) { size = ISR_STACK / 4; base = P(IsrStack) + (IsrTop -= size); if(top < 2 * size) Fail("CSUBs in an interrupt call one another without end"); }
    else {                                      /* a part of what is left of this thread's */
        uint64_t limit = WinStackLow(), sp = WinSP();
        size = sp - limit > 0x80000 ? 0x20000 : (uint32_t)(sp - limit) / 4 & ~15u;
        if(sp < limit + 0x8000) error("Stack overflow");
        base = P(__builtin_alloca_with_align(size, 128));
    }
    a.limit = base + 16; a.r[13] = (base + size - 4 * 14) & ~7u;
    for(int i = 0; i < 4 && i < n; i++) a.r[i] = arg[i];
    p = (uint32_t *)(uintptr_t)a.r[13];
    for(int i = 4; i < 16; i++) p[i - 4] = i < n ? arg[i] : 0;
    CellsIn();
    Running[isr] = &a;
    e = ArmRun(&a, ArmFind(to & ~1u), to);
    Running[isr] = NULL;
    if(isr) IsrTop = top;
    WinPrimask = mask;                          /* (as it was, had the CSUB turned the interrupts off and not on again) */
    if(Written) { Written = 0; WinHwSettle(); }
    CellsOut();
    if(e != ARM_DONE) Stopped(&a, e);
    return a.r[0] | (uint64_t)a.r[1] << 32;
}
/* CallCFunction(): code, the record's; before it are its length and the place in it where it starts */
long long WinCSub(char *cmd, unsigned int *code, unsigned int start, void *const *args) {
    uint32_t arg[16];
    for(int i = 0; i < 16; i++) arg[i] = P(args[i]);
    Prepare(P(code), code[-2] - 4, cmd);
    return (long long)Go((P(code) + start * 4) | 1, arg, 16, cmd);
}
/* CallCFuncmSec() and CallCFuncInt1() to 4: in an interrupt. (Were one called otherwise, it would be an ordinary run) */
void WinCSubInt(unsigned int to) {
    if(!WinInISR) { Go(to, NULL, 0, NULL); return; }
    ArmInterrupts++; ArmStop = 1; Since = OsMicros(); IsrTop = ISR_STACK; Isr = 1;
    if(!WinSetjmp(&Back)) Go(to, NULL, 0, NULL);
    Isr = 0; ArmStop = MMAbort;
}
void WinCSubTick(void) { ArmStop = MMAbort; }   /* each millisecond */
void WinCSubReset(void) {                       /* MMBasic starts again */
    Running[0] = Running[1] = NULL; IsLater = Isr = Written = 0; ArmStop = 0;
    Gone[0] = Gone[1] = First = NULL;           /* (lost, not freed: the reset may have come at any place) */
    memset(Low, 0, sizeof(Low));
    ArmFused(0); Tables();
}
