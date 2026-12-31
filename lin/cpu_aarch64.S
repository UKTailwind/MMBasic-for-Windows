/* The parts C cannot do, for a 64-bit ARM processor under Linux's calling convention (x0 to x7 and d0 to d7 the arguments; x19 to x30, d8 to d15 kept).
   WinStackLimit, the lowest address of the stack in use, goes with the stack: win/csub.c looks at it. */
#ifdef __aarch64__
        .section .note.GNU-stack,"",%progbits
        .bss
        .balign 8
        .globl  WinStackLimit
WinStackLimit: .skip 8
        .text
        .balign 4
.macro  LIMIT   op, reg, by                     /* ldr or str of it, by way of another register */
        adrp    \by, WinStackLimit
        \op     \reg, [\by, :lo12:WinStackLimit]
.endm

/* int WinSetjmp(WinJmp *b): r[4] (word 8) is the stack pointer */
        .globl  WinSetjmp
WinSetjmp:
        mov     x9, sp
        stp     x19, x20, [x0]
        stp     x21, x22, [x0, #16]
        stp     x9, x23, [x0, #32]
        stp     x24, x25, [x0, #48]
        stp     x26, x27, [x0, #64]
        stp     x28, x29, [x0, #80]
        stp     x30, xzr, [x0, #96]
        stp     d8, d9, [x0, #112]
        stp     d10, d11, [x0, #128]
        stp     d12, d13, [x0, #144]
        stp     d14, d15, [x0, #160]
        LIMIT   ldr, x9, x10
        str     x9, [x0, #240]
        mov     w0, #0
        ret

/* void WinLongjmp(WinJmp *b, int v) */
        .globl  WinLongjmp
WinLongjmp:
        ldr     x9, [x0, #240]
        LIMIT   str, x9, x10
        ldp     x19, x20, [x0]
        ldp     x21, x22, [x0, #16]
        ldp     x9, x23, [x0, #32]
        ldp     x24, x25, [x0, #48]
        ldp     x26, x27, [x0, #64]
        ldp     x28, x29, [x0, #80]
        ldr     x30, [x0, #96]
        ldp     d8, d9, [x0, #112]
        ldp     d10, d11, [x0, #128]
        ldp     d12, d13, [x0, #144]
        ldp     d14, d15, [x0, #160]
        mov     sp, x9
        cmp     w1, #0
        csinc   w0, w1, wzr, ne
        ret

/* void ThreadSwap(uint32_t **from, uint32_t *to): Thread.c's switch; WinStackMake (win/hal.c) makes a stack as it leaves one */
        .globl  ThreadSwap
ThreadSwap:
        sub     sp, sp, #176
        LIMIT   ldr, x9, x10
        str     x9, [sp]
        stp     d8, d9, [sp, #16]
        stp     d10, d11, [sp, #32]
        stp     d12, d13, [sp, #48]
        stp     d14, d15, [sp, #64]
        stp     x19, x20, [sp, #80]
        stp     x21, x22, [sp, #96]
        stp     x23, x24, [sp, #112]
        stp     x25, x26, [sp, #128]
        stp     x27, x28, [sp, #144]
        stp     x29, x30, [sp, #160]
        mov     x9, sp
        str     x9, [x0]
        mov     sp, x1
        ldr     x9, [sp]
        LIMIT   str, x9, x10
        ldp     d8, d9, [sp, #16]
        ldp     d10, d11, [sp, #32]
        ldp     d12, d13, [sp, #48]
        ldp     d14, d15, [sp, #64]
        ldp     x19, x20, [sp, #80]
        ldp     x21, x22, [sp, #96]
        ldp     x23, x24, [sp, #112]
        ldp     x25, x26, [sp, #128]
        ldp     x27, x28, [sp, #144]
        ldp     x29, x30, [sp, #160]
        add     sp, sp, #176
        ret

/* uint64_t WinCallAny(void *fn, const uint64_t *arg, const uint64_t *farg, uint64_t *d0): fn with 12 whole numbers and 8 floats, each kind in the
   registers it has for it, the last 4 whole ones on the stack. Its result, and the one it would leave as a float (win/csub.c) */
        .globl  WinCallAny
WinCallAny:
        stp     x29, x30, [sp, #-32]!
        mov     x29, sp
        str     x19, [sp, #16]
        mov     x19, x3
        mov     x16, x0
        mov     x17, x1
        ldp     d0, d1, [x2]
        ldp     d2, d3, [x2, #16]
        ldp     d4, d5, [x2, #32]
        ldp     d6, d7, [x2, #48]
        ldp     x9, x10, [x17, #64]
        ldp     x11, x12, [x17, #80]
        sub     sp, sp, #32
        stp     x9, x10, [sp]
        stp     x11, x12, [sp, #16]
        ldp     x0, x1, [x17]
        ldp     x2, x3, [x17, #16]
        ldp     x4, x5, [x17, #32]
        ldp     x6, x7, [x17, #48]
        blr     x16
        str     d0, [x19]
        mov     sp, x29
        ldr     x19, [sp, #16]
        ldp     x29, x30, [sp], #32
        ret

/* void WinCall2On(void (*fn)(int, int), int a, int b, void *stacktop): fn(a, b) on another stack */
        .globl  WinCall2On
WinCall2On:
        stp     x29, x30, [sp, #-16]!
        mov     x29, sp
        mov     x9, x0
        mov     w0, w1
        mov     w1, w2
        and     x3, x3, #-16
        mov     sp, x3
        LIMIT   ldr, x11, x10
        stp     x11, xzr, [sp, #-16]!           /* (kept on the new stack) */
        mov     x11, #0x4000000
        sub     x3, x3, x11
        LIMIT   str, x3, x10
        blr     x9
        ldr     x11, [sp], #16
        LIMIT   str, x11, x10
        mov     sp, x29
        ldp     x29, x30, [sp], #16
        ret

/* void WinRunOn(void (*fn)(void), void *stacktop, void *stacklimit): never returns */
        .globl  WinRunOn
WinRunOn:
        and     x1, x1, #-16
        LIMIT   str, x2, x10
        mov     sp, x1
        mov     x29, #0
        mov     x30, #0
        blr     x0
        brk     #1

/* void LoaderModCall(...): Loader.c's ldmodfn on the module's stack (ldmodsp its top), with the arguments as they came (those in registers) and its result
   as it leaves it */
        .globl  LoaderModCall
LoaderModCall:
        stp     x29, x30, [sp, #-16]!
        mov     x29, sp
        adrp    x9, ldmodsp
        ldr     w9, [x9, :lo12:ldmodsp]
        and     x9, x9, #-16
        LIMIT   ldr, x11, x10
        mov     sp, x9
        stp     x11, xzr, [sp, #-16]!
        sub     x9, x9, #0x100, lsl #12         /* (WinAppStack's least) */
        LIMIT   str, x9, x10
        adrp    x9, ldmodfn
        ldr     x9, [x9, :lo12:ldmodfn]
        blr     x9
        ldr     x11, [sp], #16
        LIMIT   str, x11, x10
        mov     sp, x29
        ldp     x29, x30, [sp], #16
        ret

/* the ends of the interpreter's stack, where the firmware's linker script has them (win/pre.h) */
        .globl  _ebss
        .set    _ebss, 0x21000000
        .globl  _estack
        .set    _estack, 0x21400000
#endif
