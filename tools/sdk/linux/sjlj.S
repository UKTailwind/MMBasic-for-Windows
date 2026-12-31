/* setjmp and longjmp for a program for MMBasic for Linux: they work on any stack, and have no check of it */
        .section .note.GNU-stack,"",%progbits
        .text
        .globl  setjmp
        .globl  _setjmp
        .globl  longjmp
        .globl  _longjmp
#ifdef __x86_64__
setjmp:
_setjmp:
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
        xorl    %eax, %eax
        ret
longjmp:
_longjmp:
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
#elif defined(__aarch64__)
setjmp:
_setjmp:
        mov     x9, sp
        stp     x19, x20, [x0]
        stp     x21, x22, [x0, #16]
        stp     x23, x24, [x0, #32]
        stp     x25, x26, [x0, #48]
        stp     x27, x28, [x0, #64]
        stp     x29, x30, [x0, #80]
        str     x9, [x0, #96]
        stp     d8, d9, [x0, #112]
        stp     d10, d11, [x0, #128]
        stp     d12, d13, [x0, #144]
        stp     d14, d15, [x0, #160]
        mov     w0, #0
        ret
longjmp:
_longjmp:
        ldp     x19, x20, [x0]
        ldp     x21, x22, [x0, #16]
        ldp     x23, x24, [x0, #32]
        ldp     x25, x26, [x0, #48]
        ldp     x27, x28, [x0, #64]
        ldp     x29, x30, [x0, #80]
        ldr     x9, [x0, #96]
        ldp     d8, d9, [x0, #112]
        ldp     d10, d11, [x0, #128]
        ldp     d12, d13, [x0, #144]
        ldp     d14, d15, [x0, #160]
        mov     sp, x9
        cmp     w1, #0
        csinc   w0, w1, wzr, ne
        ret
#endif
