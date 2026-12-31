/* arm.h: the interpreter of ARM machine code (arm.c), and what it needs from outside: csub.c for MMBasic, test/arm_run.c for the tests. */
#ifndef WIN_ARM_H
#define WIN_ARM_H
#include <stdint.h>
typedef union { double d[16]; float s[32]; uint64_t q[16]; uint32_t w[32]; } ArmFp;
/* an instruction made ready: what to do, its registers, its number or address. cc: an IT's condition for it; len: halfwords to the next one */
typedef struct { uint8_t op, op2, d, n, m, x, cc, len; uint32_t i, pc; } ArmI;
typedef struct { uint32_t base, size; ArmI *code; } ArmCode;       /* a piece of machine code, all of it made ready: an ArmI for each halfword */
/* A processor. Everything about a run is here and on the C stack, so runs can be inside one another, in threads and in an interrupt, and an error's longjmp out of
   one leaves nothing behind */
typedef struct {
    uint32_t r[16];
    uint32_t nz, c, v, q, ge;                   /* the flags. nz: the last result: Z is nz == 0, N its top bit */
    uint32_t fnz, fc, fv, fpscr;                /* the FPU's */
    ArmFp f;
    uint32_t limit;                             /* the stack's lowest address */
    uint32_t t, pc, word;                       /* a jump's address; where a run stopped, and the instruction there */
    uint32_t mark, marked;                      /* LDREX's */
    const ArmI *code; uint32_t count;           /* the instructions it is among: a wild address stops it anywhere (csub.c) */
    const char *who, *line;                     /* csub.c's: whose code, and the BASIC line that called it */
} Arm;
enum { ARM_DONE, ARM_UNKNOWN, ARM_NOTCODE, ARM_STACK, ARM_ENDED };
#define ARM_RETURN 0xFFFFFFFFu                  /* the return address of a run's first routine */
#define ARM_CALLS  0xF0000000u                  /* from here up: MMBasic's functions, by numbers of csub.c's own */

uint32_t ArmRoom(uint32_t base, uint32_t size);                     /* the bytes that ArmReady() needs */
void ArmReady(ArmCode *c, uint32_t base, uint32_t size, void *room);
int ArmRun(Arm *a, const ArmCode *c, uint32_t entry);               /* to the end of the routine: ARM_DONE, or why not (a->pc, a->word) */
int ArmFused(int own);                          /* multiply-add by the PC's instruction, or (own, or it has none) by arm.c's: 1 if the PC's */

/* from outside */
extern volatile int ArmStop;                    /* looked at in each jump */
void ArmStopped(Arm *a);                        /* it is set */
int ArmCall(Arm *a, uint32_t t);                /* a call of an address above ARM_CALLS: ARM_DONE to go on */
uint32_t ArmPlace(uint32_t a, int write);       /* an address below &H10000000, or of &H4, &H5, &HE or &HF: where it is in Windows' memory */
const ArmCode *ArmFind(uint32_t a);             /* code that is ready, or NULL */
uint32_t ArmSpecial(int reg, int write, uint32_t v);                /* MRS and MSR: PRIMASK and so on */
extern volatile uint32_t ArmInterrupts;         /* counts the interrupts that ran ARM code: an LDREX before one is void */
#endif
