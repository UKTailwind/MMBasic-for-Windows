/* setjmp and longjmp, without Windows' unwinding: they work on any stack (win/cpu.S has MMBasic's own) */
        .text
        .globl  setjmp
        .globl  _setjmp
setjmp:
_setjmp:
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
        xorl    %eax, %eax
        ret
        .globl  longjmp
        .globl  _longjmp
longjmp:
_longjmp:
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
