/* The parts C cannot do, for x86-64 under Linux's calling convention (rdi, rsi, rdx, rcx, r8, r9; rbx, rbp, r12-r15 kept).
   WinStackLimit, the lowest address of the stack in use, goes with the stack: win/csub.c looks at it. */
#ifdef __x86_64__
        .section .note.GNU-stack,"",@progbits
        .bss
        .balign 8
        .globl  WinStackLimit
WinStackLimit: .skip 8
        .text

/* int WinSetjmp(WinJmp *b): r[4] (word 8) is the stack pointer */
        .globl  WinSetjmp
WinSetjmp:
        movq    %rbx, 0(%rdi)
        movq    %rbp, 8(%rdi)
        leaq    8(%rsp), %rax
        movq    %rax, 32(%rdi)
        movq    %r12, 40(%rdi)
        movq    %r13, 48(%rdi)
        movq    %r14, 56(%rdi)
        movq    %r15, 64(%rdi)
        movq    (%rsp), %rax
        movq    %rax, 72(%rdi)
        movq    WinStackLimit, %rax
        movq    %rax, 240(%rdi)
        xorl    %eax, %eax
        ret

/* void WinLongjmp(WinJmp *b, int v) */
        .globl  WinLongjmp
WinLongjmp:
        movq    240(%rdi), %rax
        movq    %rax, WinStackLimit
        movq    0(%rdi), %rbx
        movq    8(%rdi), %rbp
        movq    40(%rdi), %r12
        movq    48(%rdi), %r13
        movq    56(%rdi), %r14
        movq    64(%rdi), %r15
        movq    72(%rdi), %rdx
        movq    32(%rdi), %rsp
        movl    %esi, %eax
        testl   %eax, %eax
        jnz     1f
        incl    %eax
1:      jmp     *%rdx

/* void ThreadSwap(uint32_t **from, uint32_t *to): Thread.c's switch; WinStackMake (win/hal.c) makes a stack as it leaves one */
        .globl  ThreadSwap
ThreadSwap:
        pushq   %rbx
        pushq   %rbp
        pushq   %r12
        pushq   %r13
        pushq   %r14
        pushq   %r15
        pushq   WinStackLimit
        movq    %rsp, (%rdi)
        movq    %rsi, %rsp
        popq    WinStackLimit
        popq    %r15
        popq    %r14
        popq    %r13
        popq    %r12
        popq    %rbp
        popq    %rbx
        ret

/* uint64_t WinCallAny(void *fn, const uint64_t *arg, const uint64_t *farg, uint64_t *xmm0): fn with 12 whole numbers and 8 floats, each kind in the
   registers it has for it, the last 6 whole ones on the stack. Its result, and the one it would leave as a float (win/csub.c) */
        .globl  WinCallAny
WinCallAny:
        pushq   %rbx
        subq    $48, %rsp
        movq    %rcx, %rbx
        movq    %rdi, %r11
        movq    %rsi, %r10
        movq    0(%rdx), %xmm0
        movq    8(%rdx), %xmm1
        movq    16(%rdx), %xmm2
        movq    24(%rdx), %xmm3
        movq    32(%rdx), %xmm4
        movq    40(%rdx), %xmm5
        movq    48(%rdx), %xmm6
        movq    56(%rdx), %xmm7
        movups  48(%r10), %xmm8
        movups  64(%r10), %xmm9
        movups  80(%r10), %xmm10
        movups  %xmm8, 0(%rsp)
        movups  %xmm9, 16(%rsp)
        movups  %xmm10, 32(%rsp)
        movq    0(%r10), %rdi
        movq    8(%r10), %rsi
        movq    16(%r10), %rdx
        movq    24(%r10), %rcx
        movq    32(%r10), %r8
        movq    40(%r10), %r9
        movl    $8, %eax
        call    *%r11
        movq    %xmm0, (%rbx)
        addq    $48, %rsp
        popq    %rbx
        ret

/* void WinCall2On(void (*fn)(int, int), int a, int b, void *stacktop): fn(a, b) on another stack */
        .globl  WinCall2On
WinCall2On:
        pushq   %rbp
        movq    %rsp, %rbp
        movq    %rdi, %rax
        movl    %esi, %edi
        movl    %edx, %esi
        andq    $-16, %rcx
        movq    %rcx, %rsp
        pushq   WinStackLimit                   /* (kept on the new stack) */
        pushq   $0
        subq    $0x4000000, %rcx
        movq    %rcx, WinStackLimit
        call    *%rax
        popq    %rax
        popq    WinStackLimit
        movq    %rbp, %rsp
        popq    %rbp
        ret

/* void WinRunOn(void (*fn)(void), void *stacktop, void *stacklimit): never returns */
        .globl  WinRunOn
WinRunOn:
        andq    $-16, %rsi
        movq    %rdx, WinStackLimit
        movq    %rsi, %rsp
        xorl    %ebp, %ebp
        call    *%rdi
        int3

/* void LoaderModCall(...): Loader.c's ldmodfn on the module's stack (ldmodsp its top), with the arguments as they came (those in registers) and its result
   as it leaves it */
        .globl  LoaderModCall
LoaderModCall:
        pushq   %rbp
        movq    %rsp, %rbp
        movl    ldmodsp, %r11d
        andq    $-16, %r11
        movq    %r11, %rsp
        pushq   WinStackLimit
        pushq   $0
        subq    $0x100000, %r11                 /* (WinAppStack's least) */
        movq    %r11, WinStackLimit
        call    *ldmodfn
        popq    %r11
        popq    WinStackLimit
        movq    %rbp, %rsp
        popq    %rbp
        ret

/* the ends of the interpreter's stack, where the firmware's linker script has them (win/pre.h) */
        .globl  _ebss
        .set    _ebss, 0x21000000
        .globl  _estack
        .set    _estack, 0x21400000
#endif
