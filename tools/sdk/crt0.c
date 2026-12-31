/* crt0.c: the start of a program or module for MMBasic for Windows or Linux (tools/sdk/crt0.c's part for the CMM2). The loader calls _start(start)
   on the program's own stack. MIT License, as cmm2img.h. */
#include <stdlib.h>
#include <string.h>
#include "cmm2.h"
#include "../../Inc/cmm2win.h"
const struct cmm2_services *cmm2;
cmm2img_start *cmm2_start;
#ifdef __ELF__
#define KEEP __attribute__((section(".keep")))
#else
#define KEEP __attribute__((section(".keep,\"dw\"#")))
#endif
static const cmm2win_services *cmm2win KEEP;      /* (not in .data: a program may put that back and start again) */
/* the CMM2's faster RAM has none of a program's code in it here, but it is there (win/os.c), and a program may use what its code leaves (the Amiga's rows) */
__asm__(".globl __axi_start, __axi_end, __itcm_start, __itcm_end\n.set __axi_start, 0x24000000\n.set __axi_end, 0x24000000\n.set __itcm_start, 0xA000\n.set __itcm_end, 0xA000");
unsigned cmm2_hw(unsigned a) { return cmm2win ? cmm2win->hw(a) : a; }       /* (arm.py's calls: see cmm2win.h) */
unsigned cmm2_irqs_off(unsigned v) {             /* 1: interrupts off, 0: on; 2: how they are */
    if(!cmm2win || cmm2win->size < sizeof(*cmm2win)) return 0;
    __asm__ volatile("" ::: "memory"); if(v < 2) *cmm2win->primask = v; __asm__ volatile("" ::: "memory"); return *cmm2win->primask;
}
extern void cmm2_time_init(void);
static void *keep_sp KEEP;
#if defined(__ELF__) && !defined(CMM2_BUILTIN)
extern void (*__init_array_start[])(void), (*__init_array_end[])(void);
static void ctors(void) { for(void (**f)(void) = __init_array_start; f < __init_array_end; f++) (*f)(); }
#elif !defined(CMM2_BUILTIN)
extern void (*__CTOR_LIST__[])(void);           /* -1, the constructors, 0: run from the last */
static void ctors(void) { int n = 0; while(__CTOR_LIST__[n + 1]) n++; while(n) __CTOR_LIST__[n--](); }
#else
static void ctors(void) {}                      /* (a module in the exe has none: C) */
#endif
void __main(void) {}                            /* (gcc's main() calls it for the constructors: they have been run) */
#ifdef CMM2_MODULE
extern const void *module_main(void);
static const void *start(cmm2img_start *s) { cmm2 = s->svc; cmm2_start = s; cmm2_time_init(); ctors(); return module_main(); }
#else
extern int main(int argc, char **argv);
static int start(cmm2img_start *s) { cmm2 = s->svc; if(!keep_sp) keep_sp = __builtin_frame_address(0); cmm2_start = s; cmm2_time_init(); ctors(); exit(main(s->argc, s->argv)); }
#endif
#if defined(CMM2_BUILTIN)
const
#elif !defined(__ELF__)
__attribute__((dllexport))
#endif
cmm2win_header CMM2_HEAD = { CMM2WIN_MAGIC, CMM2_API, CMM2_KIND, CMM2_FLAGS, 1, CMM2_STACK, CMM2_HEAP, (void *)start, &cmm2win };
#ifndef __ELF__
int __attribute__((ms_abi)) cmm2_dllmain(void *h, unsigned long why, void *r) { (void)h; (void)why; (void)r; return 1; }
#endif
/* a program that starts itself again (the CMM2's way: its .data put back, .bss cleared, _start called): cmm2win_keep() first, at its start */
extern char __data_start__[], __data_end__[], __bss_start__[], __bss_end__[];
#if !defined(CMM2_MODULE) && !(defined(__ELF__) && defined(CMM2_BUILTIN))
static struct { char *data; cmm2img_start *start; } keep KEEP;
void cmm2win_keep(void) {
    if(keep.data) return;
    size_t n = __data_end__ - __data_start__; char *p = (char *)cmm2_start->heap + cmm2_start->heap_size - ((n + 15) & ~15ull);
    keep.start = cmm2_start; cmm2_start->heap_size -= (n + 15) & ~15ull; keep.data = memcpy(p, __data_start__, n);
}
__attribute__((noreturn)) void cmm2win_again(void) {
    size_t i, n = __data_end__ - __data_start__, m = __bss_end__ - __bss_start__; volatile char *d = __data_start__, *b = __bss_start__;
    if(!keep.data) exit(0);
    for(i = 0; i < n; i++) d[i] = keep.data[i];
    for(i = 0; i < m; i++) b[i] = 0;
#ifdef __aarch64__
    __asm__ volatile("mov sp, %0\n mov x0, %1\n blr %2" :: "r"(((unsigned long long)keep_sp - 256) & ~15ull), "r"(keep.start), "r"(start) : "x0", "memory");
#elif defined(__ELF__)
    __asm__ volatile("mov %0, %%rsp\n mov %1, %%rdi\n call *%2\n ud2" :: "r"(((unsigned long long)keep_sp - 256) & ~15ull), "r"(keep.start), "r"(start) : "rdi", "memory");
#else
    __asm__ volatile("mov %0, %%rsp\n sub $40, %%rsp\n mov %1, %%rcx\n call *%2\n ud2" :: "r"(((unsigned long long)keep_sp - 256) & ~15ull), "r"(keep.start), "r"(start) : "rcx", "memory");
#endif
    __builtin_unreachable();
}
#endif
int cmm2_axi_load(void) { return 0; }           /* (the CMM2's faster RAM: everything is where it runs) */
void cmm2_axi_unload(void) {}
