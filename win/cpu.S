/* The parts C cannot do, for x86-64 under Windows' calling convention (rcx, rdx, r8, r9; rbx, rbp, rdi, rsi, r12-r15 and
   xmm6-xmm15 kept). The thread block's stack limits go with the stack: Windows checks them (exceptions, guard pages). */
        .text

/* int WinSetjmp(WinJmp *b): r[4] (word 8) is the stack pointer */
        .globl  WinSetjmp
WinSetjmp:
        movq    %rbx, 0(%rcx)
        movq    %rbp, 8(%rcx)
        movq    %rdi, 16(%rcx)
        movq    %rsi, 24(%rcx)
        leaq    8(%rsp), %rax
        movq    %rax, 32(%rcx)
        movq    %r12, 40(%rcx)
        movq    %r13, 48(%rcx)
        movq    %r14, 56(%rcx)
        movq    %r15, 64(%rcx)
        movq    (%rsp), %rax
        movq    %rax, 72(%rcx)
        movups  %xmm6, 80(%rcx)
        movups  %xmm7, 96(%rcx)
        movups  %xmm8, 112(%rcx)
        movups  %xmm9, 128(%rcx)
        movups  %xmm10, 144(%rcx)
        movups  %xmm11, 160(%rcx)
        movups  %xmm12, 176(%rcx)
        movups  %xmm13, 192(%rcx)
        movups  %xmm14, 208(%rcx)
        movups  %xmm15, 224(%rcx)
        movq    %gs:0x08, %rax
        movq    %rax, 240(%rcx)
        movq    %gs:0x10, %rax
        movq    %rax, 248(%rcx)
        movq    %gs:0x1478, %rax
        movq    %rax, 256(%rcx)
        xorl    %eax, %eax
        ret

/* void WinLongjmp(WinJmp *b, int v) */
        .globl  WinLongjmp
WinLongjmp:
        movq    240(%rcx), %rax
        movq    %rax, %gs:0x08
        movq    248(%rcx), %rax
        movq    %rax, %gs:0x10
        movq    256(%rcx), %rax
        movq    %rax, %gs:0x1478
        movups  80(%rcx), %xmm6
        movups  96(%rcx), %xmm7
        movups  112(%rcx), %xmm8
        movups  128(%rcx), %xmm9
        movups  144(%rcx), %xmm10
        movups  160(%rcx), %xmm11
        movups  176(%rcx), %xmm12
        movups  192(%rcx), %xmm13
        movups  208(%rcx), %xmm14
        movups  224(%rcx), %xmm15
        movq    0(%rcx), %rbx
        movq    8(%rcx), %rbp
        movq    16(%rcx), %rdi
        movq    24(%rcx), %rsi
        movq    40(%rcx), %r12
        movq    48(%rcx), %r13
        movq    56(%rcx), %r14
        movq    64(%rcx), %r15
        movq    72(%rcx), %r8
        movq    32(%rcx), %rsp
        movl    %edx, %eax
        testl   %eax, %eax
        jnz     1f
        incl    %eax
1:      jmp     *%r8

/* void ThreadSwap(uint32_t **from, uint32_t *to): Thread.c's switch */
        .globl  ThreadSwap
ThreadSwap:
        pushq   %rbx
        pushq   %rbp
        pushq   %rdi
        pushq   %rsi
        pushq   %r12
        pushq   %r13
        pushq   %r14
        pushq   %r15
        pushq   %gs:0x08
        pushq   %gs:0x10
        pushq   %gs:0x1478
        subq    $160, %rsp
        movups  %xmm6, 0(%rsp)
        movups  %xmm7, 16(%rsp)
        movups  %xmm8, 32(%rsp)
        movups  %xmm9, 48(%rsp)
        movups  %xmm10, 64(%rsp)
        movups  %xmm11, 80(%rsp)
        movups  %xmm12, 96(%rsp)
        movups  %xmm13, 112(%rsp)
        movups  %xmm14, 128(%rsp)
        movups  %xmm15, 144(%rsp)
        movq    %rsp, (%rcx)
        movq    %rdx, %rsp
        movups  0(%rsp), %xmm6
        movups  16(%rsp), %xmm7
        movups  32(%rsp), %xmm8
        movups  48(%rsp), %xmm9
        movups  64(%rsp), %xmm10
        movups  80(%rsp), %xmm11
        movups  96(%rsp), %xmm12
        movups  112(%rsp), %xmm13
        movups  128(%rsp), %xmm14
        movups  144(%rsp), %xmm15
        addq    $160, %rsp
        popq    %gs:0x1478
        popq    %gs:0x10
        popq    %gs:0x08
        popq    %r15
        popq    %r14
        popq    %r13
        popq    %r12
        popq    %rsi
        popq    %rdi
        popq    %rbp
        popq    %rbx
        ret

/* uint64_t WinCallAny(void *fn, const uint64_t *arg, uint64_t *xmm0): fn with 12 numbers, whatever they are: the first four both as whole numbers and as
   floats, as its rules have each in the register of its place, the others on the stack. Its result, and the one it would leave as a float (csub.c) */
        .globl  WinCallAny
WinCallAny:
        pushq   %rbx
        subq    $96, %rsp
        movq    %r8, %rbx
        movq    %rcx, %rax
        movq    %rdx, %r10
        movups  32(%r10), %xmm0
        movups  48(%r10), %xmm1
        movups  64(%r10), %xmm2
        movups  80(%r10), %xmm3
        movups  %xmm0, 32(%rsp)
        movups  %xmm1, 48(%rsp)
        movups  %xmm2, 64(%rsp)
        movups  %xmm3, 80(%rsp)
        movq    0(%r10), %rcx
        movq    8(%r10), %rdx
        movq    16(%r10), %r8
        movq    24(%r10), %r9
        movq    %rcx, %xmm0
        movq    %rdx, %xmm1
        movq    %r8, %xmm2
        movq    %r9, %xmm3
        call    *%rax
        movq    %xmm0, (%rbx)
        addq    $96, %rsp
        popq    %rbx
        ret

/* void WinCall2On(void (*fn)(int, int), int a, int b, void *stacktop): fn(a, b) on another stack */
        .globl  WinCall2On
WinCall2On:
        pushq   %rbp
        movq    %rsp, %rbp
        movq    %rcx, %rax
        movl    %edx, %ecx
        movl    %r8d, %edx
        andq    $-16, %r9
        leaq    -32(%r9), %rsp
        pushq   %gs:0x08                        /* (kept on the new stack, which is ours to the top) */
        pushq   %gs:0x10
        movq    %r9, %gs:0x08
        leaq    -0x4000000(%r9), %r10
        movq    %r10, %gs:0x10
        subq    $32, %rsp
        call    *%rax
        addq    $32, %rsp
        popq    %gs:0x10
        popq    %gs:0x08
        movq    %rbp, %rsp
        popq    %rbp
        ret

/* void WinRunOn(void (*fn)(void), void *stacktop, void *stacklimit): never returns */
        .globl  WinRunOn
WinRunOn:
        andq    $-16, %rdx
        movq    %rdx, %gs:0x08
        movq    %r8, %gs:0x10
        movq    %r8, %gs:0x1478                 /* (where Windows takes its own guard pages to end) */
        movq    %rdx, %rsp
        xorl    %ebp, %ebp
        subq    $32, %rsp
        call    *%rcx
        int3

/* void LoaderModCall(...): Loader.c's ldmodfn on the module's stack (ldmodsp its top), with the arguments as they came (four at
   most) and its result as it leaves it */
        .globl  LoaderModCall
LoaderModCall:
        pushq   %rbp
        movq    %rsp, %rbp
        movl    ldmodsp(%rip), %eax
        leaq    -32(%rax), %rsp
        pushq   %gs:0x08
        pushq   %gs:0x10
        movq    %rax, %gs:0x08
        subq    $0x100000, %rax                 /* (WinAppStack's least) */
        movq    %rax, %gs:0x10
        subq    $32, %rsp
        call    *ldmodfn(%rip)
        addq    $32, %rsp
        popq    %gs:0x10
        popq    %gs:0x08
        movq    %rbp, %rsp
        popq    %rbp
        ret

/* the ends of the interpreter's stack, where the firmware's linker script has them (pre.h) */
        .globl  _ebss
        .set    _ebss, 0x21000000
        .globl  _estack
        .set    _estack, 0x21400000
