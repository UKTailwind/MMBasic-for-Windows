/* cxx.c: what the C++ library asks of the system for its exceptions. It would look for the program's tables among those that Linux loaded, and this
   one is loaded by MMBasic, so they are given here; and there is one thread. MIT License, as cmm2img.h. */
#include <elf.h>
#include <stddef.h>
#include <stdint.h>
extern char __executable_start[], _end[], __eh_frame_hdr_start[];
struct eh_globals { void *caught; unsigned uncaught; };
static struct eh_globals one;
struct eh_globals *__cxa_get_globals(void) { return &one; }
struct eh_globals *__cxa_get_globals_fast(void) { return &one; }
#define MINE(p) ((char *)(p) >= __executable_start && (char *)(p) < _end)
struct found { unsigned long long flags; void *start, *end; void *map; void *eh_frame; };       /* (dlfcn.h's struct dl_find_object, which newer libraries ask) */
int _dl_find_object(void *pc, struct found *f) {
    if(!MINE(pc)) return -1;
    f->flags = 0; f->start = __executable_start; f->end = _end; f->map = NULL; f->eh_frame = __eh_frame_hdr_start;
    return 0;
}
struct info { Elf64_Addr addr; const char *name; const Elf64_Phdr *phdr; Elf64_Half phnum; unsigned long long adds, subs; size_t tls_modid; void *tls_data; };
int dl_iterate_phdr(int (*fn)(struct info *, size_t, void *), void *arg) {
    const Elf64_Ehdr *h = (const Elf64_Ehdr *)__executable_start; struct info i = {0, "", (const Elf64_Phdr *)(__executable_start + h->e_phoff), h->e_phnum, 1, 0, 0, NULL};
    return fn(&i, sizeof(i), arg);
}
#include <stdio.h>
extern FILE cmm2_std[3];
FILE *lib_stderr __asm__("stderr") = &cmm2_std[2];              /* (where its last words go) */
char __libc_single_threaded = 1;
