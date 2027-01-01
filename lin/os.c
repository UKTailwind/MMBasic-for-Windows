/* Linux: the memory map, the clock, the interrupts and the reset. No CMM2 header is included here. (win/os.c is Windows' of it)

   The program is linked at a low address and its memory put where the CMM2 has it, so that the source's 32-bit addresses
   hold. The chip's registers are plain memory: a write to one does nothing by itself.

   Interrupts: a timer sends the interpreter's thread a signal each millisecond, and the firmware's handlers run in it, on a stack of their own.
   So, as on the ARM, a handler runs to its end between two instructions of the program. __disable_irq() sets WinPrimask: a signal that comes then
   leaves word (WinTickDue), and __enable_irq() has it run (win/cpu.h). A handler must not use anything that takes a lock the interrupted code may
   hold: no heap, no files, no printf.

   lin/x86_64.h and lin/aarch64.h have what depends on the processor. */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <link.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <dlfcn.h>
#include <elf.h>
#include <sys/prctl.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/personality.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <ucontext.h>
#include <linux/futex.h>
#include "cmm2win.h"
#include "os.h"
#include "lin.h"
#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif
#define AT(a) ((void *)(uintptr_t)(a))

volatile uint32_t WinPrimask = 1, WinBasepri = 0, WinInISR = 0, WinTickDue;
void WinRunOn(void (*fn)(void), void *stacktop, void *stacklimit);
int OsArgc; char **OsArgv;
static pid_t MainId; static volatile int ResetDue, ResetAsked, Stopped, Sent;   /* (Sent: to the reset, so that a slow one is not begun again) */
static struct timespec Start; static int LogFile = -1; static uint32_t Page;
#define SIGTICK SIGUSR1

#define STACK_BASE 0x21000000u
#define STACK_SIZE 0x400000u

static const struct { uint32_t base, size; int reset; } Map[] = {
    {0x1FF10000, 0x10000, 0},                   /* the chip's number and its converters' calibration */
    {0x20000000, 0x20000, 0},                   /* DTCM (the firmware's variables are in the program) */
    {STACK_BASE, STACK_SIZE, 0},                /* the interpreter's stack */
    {0x24000000, 0x80000, 0},                   /* AXI SRAM */
    {0x30000000, 0x50000, 0},                   /* D2 RAM */
    {0x38000000, 0x80000, 0},                   /* D3 RAM */
    {0x40000000, 0x40000, 1},                   /* registers: a reset clears them */
    {0x48000000, 0x40000, 1},
    {0x50000000, 0x3010000, 1},
    {0x58000000, 0x40000, 1},
    {0x5C000000, 0x10000, 1},
    {0x60000000, 0x8000000, 0},                 /* a loadable program's heap and stack */
    {0xD0000000, 0x2000000, 0},                 /* SDRAM */
    {0xE0000000, 0x100000, 1},                  /* the processor's own */
};

/* ---- the log, messages, the end ---- */
void OsLog(const char *fmt, ...) {              /* (one write, no stdio: a handler may call it) */
    va_list ap; char t[1500]; int n;
    if(LogFile < 0) return;
    n = snprintf(t, sizeof(t), "%10.3f ", OsMicros() / 1000.0);
    va_start(ap, fmt); n += vsnprintf(t + n, sizeof(t) - n - 1, fmt, ap); va_end(ap);
    if(n > (int)sizeof(t) - 2) n = sizeof(t) - 2;
    t[n++] = '\n';
    if(write(LogFile, t, n)) {}
}
void OsFatal(const char *msg) {
    OsLog("fatal: %s", msg);
    OsConsoleRestore();
    if(write(2, "MMBasic: ", 9) | write(2, msg, strlen(msg)) | write(2, "\n", 1)) {}
    if(!OsOptionText("console") && !OsOptionText("background")) OsWindowMessage(msg);
    OsPinsEnd();
    _exit(3);
}
void OsExit(int code) { Stopped = 1; OsConsoleRestore(); OsPinsEnd(); _exit(code); }
static int NoWindow;                            /* there is no desktop: as with -console */
const char *OsOptionText(const char *name) {
    if(NoWindow && !strcasecmp(name, "console")) return "";
    for(int i = 1; i < OsArgc; i++)
        if(OsArgv[i][0] == '-' && !strcasecmp(OsArgv[i] + 1, name)) return i + 1 < OsArgc && OsArgv[i + 1][0] != '-' ? OsArgv[i + 1] : "";
    return NULL;
}

/* ---- memory ---- */
static void *Place(uint32_t at, size_t size, int prot, int flags, int fd) {      /* at that address or not at all */
    void *p = mmap(AT(at), size, prot, MAP_FIXED_NOREPLACE | flags, fd, 0);
    if(p == MAP_FAILED) return NULL;
    if(p != AT(at)) { munmap(p, size); errno = EEXIST; return NULL; }            /* (a kernel before 4.17 takes it for a wish) */
    return p;
}
#define FRESH (MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE)
static int Room(uint32_t at, size_t size) { return Place(at, size, PROT_READ | PROT_WRITE, FRESH, -1) != NULL; }

/* files kept from one run to the next: with -home, in that folder; else in ~/.local/share/mmbasic */
static void KeepPath(char *p, const char *home, const char *own) {
    const char *h = OsOptionText("home"), *d = getenv("XDG_DATA_HOME"), *u = getenv("HOME");
    if(h && *h) { snprintf(p, 1200, "%s/%s", OsHomeDir(), home); return; }
    if(d && *d == '/') snprintf(p, 1000, "%s", d);
    else { snprintf(p, 1000, "%s/.local", u ? u : "."); mkdir(p, 0700); strcat(p, "/share"); }
    mkdir(p, 0700); strcat(p, "/mmbasic"); mkdir(p, 0755); strcat(p, "/"); strcat(p, own);
}
FILE *OsSettings(int write) { char p[1300]; KeepPath(p, ".mmbasic.settings", "settings.txt"); return fopen(p, write ? "we" : "re"); }
/* the flash, 2 MB, and the backup RAM, which the CMM2's battery keeps (VAR SAVE): files, mapped where the CMM2 has them, so that what is written is kept at
   once. With another MMBasic running they are that one's, and this one has copies of its own that are not kept */
static void Kept(const char *p, uint32_t where, uint32_t size) {
    struct stat st; int f, mine; void *at = NULL;
    if((f = open(p, O_RDWR | O_CREAT | O_CLOEXEC, 0644)) >= 0) {
        mine = !flock(f, LOCK_EX | LOCK_NB);
        if(mine && !fstat(f, &st) && st.st_size != size) {
            uint8_t *b = malloc(size);
            memset(b, 0xFF, size);
            if(ftruncate(f, 0) || pwrite(f, b, size, 0) != (ssize_t)size) OsLog("%s: %s", p, strerror(errno));
            free(b);
        }
        if(!fstat(f, &st) && st.st_size == size) at = Place(where, size, PROT_READ | PROT_WRITE, mine ? MAP_SHARED : MAP_PRIVATE, f);
        if(!mine) close(f);                     /* (the lock lasts as long as the file is open) */
    }
    if(!at) {
        char t[80];
        OsLog("%s: %s", p, strerror(errno));
        if(!Room(where, size)) { sprintf(t, "The memory at %08X is not free.", where); OsFatal(t); }
        memset(AT(where), 0xFF, size);
    }
}
static void FlashMap(void) {
    char p[1300]; const char *o = OsOptionText("flash");
    if(o && *o) snprintf(p, sizeof(p), "%s", o); else KeepPath(p, ".mmbasic.flash", "flash.bin");
    Kept(p, 0x08000000, 0x200000);
    KeepPath(p, ".mmbasic.vars", "vars.bin"); Kept(p, 0x38800000, 0x10000);
}
/* OPTION MEMORY LARGE's three parts: their addresses are kept from the start, the memory is there only while it is asked for */
static int LargeKept;
static void KeepLib(uint32_t at, uint32_t size) { mmap(AT(at), size, PROT_NONE, (LargeKept ? MAP_FIXED : MAP_FIXED_NOREPLACE) | FRESH, -1, 0); }         /* the programs' and modules' addresses are kept too: Linux's heap would grow into them */
int OsLargeMemory(uint32_t a, uint32_t na, uint32_t b, uint32_t nb, uint32_t c, uint32_t nc) {
    if(!LargeKept) return 0;
    mmap(AT(OS_LARGE), OS_LARGE_END - OS_LARGE, PROT_NONE, MAP_FIXED | FRESH, -1, 0);
    if(!na) return 0;
    if(!mprotect(AT(a), na, PROT_READ | PROT_WRITE) && !mprotect(AT(b), nb, PROT_READ | PROT_WRITE) && !mprotect(AT(c), (nc + Page - 1) & ~(Page - 1), PROT_READ | PROT_WRITE)) return 1;
    mmap(AT(OS_LARGE), OS_LARGE_END - OS_LARGE, PROT_NONE, MAP_FIXED | FRESH, -1, 0);
    return 0;
}
static uint64_t MachineHash(uint64_t a, int k) {                    /* from the number Linux gives this installation, which it does not show */
    static char g[64]; int f;
    if(!g[0]) { if((f = open("/etc/machine-id", O_RDONLY | O_CLOEXEC)) < 0 || read(f, g, 32) < 8) gethostname(g, 32); if(f >= 0) close(f); }
    for(int i = 0; g[i]; i++) a = (a ^ (uint8_t)(g[i] + k)) * 1099511628211ull;
    return a;
}
uint32_t OsMachine(int k) { uint64_t a = MachineHash(14695981039346656037ull, 100 + k); return (uint32_t)(a >> 32 ^ a); }
static void MemoryMap(void) {
    char m[160];
    if((uintptr_t)&Map >> 32) OsFatal("Linux has put this program above 4 GB, where it cannot run.");
    for(unsigned i = 0; i < sizeof(Map) / sizeof(Map[0]); i++)
        if(!Room(Map[i].base, Map[i].size)) { sprintf(m, "The memory at %08X is not free (%.60s).", Map[i].base, strerror(errno)); OsFatal(m); }
    KeepLib(CMM2WIN_BASE_MOD, CMM2WIN_END - CMM2WIN_BASE_MOD);
    LargeKept = Place(OS_LARGE, OS_LARGE_END - OS_LARGE, PROT_NONE, FRESH, -1) != NULL;
    FlashMap();
    WinRegisters();
    uint64_t a = 14695981039346656037ull; uint8_t *id = AT(0x1FF1E800);          /* MM.INFO(ID) */
    for(int i = 0; i < 12; i++) { a = MachineHash(a, i); id[i] = (uint8_t)(a >> 32); }
    *(uint16_t *)AT(0x1FF1E820) = 12000; *(uint16_t *)AT(0x1FF1E840) = 16000; *(uint16_t *)AT(0x1FF1E860) = 24000;
}
/* pages below 2 GB: ordinary allocations are far above 4 GB */
static struct { uint32_t at, size; } Given[4096];
void *OsAlloc(uint32_t size) {
    static uint32_t next = 0x68000000; int k;   /* (above the programs' own: Memory.h's LOADER_BASE) */
    size = (size + 0xFFFF) & ~0xFFFFu;
    for(k = 0; k < 4096 && Given[k].at; k++) {}
    for(int tries = 0; k < 4096 && tries < 20000; tries++) {
        uint32_t at = next;
        next += size;
        if(next > OS_LARGE || next < at) next = 0x68000000;
        if(at + size <= OS_LARGE && at + size > at && Room(at, size)) { Given[k].at = at; Given[k].size = size; return AT(at); }
    }
    return NULL;
}
void OsFree(void *p) { for(int k = 0; p && k < 4096; k++) if(Given[k].at == (uint32_t)(uintptr_t)p) { munmap(p, Given[k].size); Given[k].at = 0; return; } }

/* a program's or a module's file (win/app.c): an ELF file linked for its own fixed place (tools/sdk). Its head (cmm2win.h) is at its entry address.
   What it uses of the C library it names, as any program does, and gets from the one that is in this process: Bind() */
typedef struct { uint32_t at, size; } Lib;
static Lib Libs[16];
#ifdef __x86_64__
enum { R_WORD = R_X86_64_64, R_GOT = R_X86_64_GLOB_DAT, R_PLT = R_X86_64_JUMP_SLOT, R_COPIED = R_X86_64_COPY };
#else
enum { R_WORD = R_AARCH64_ABS64, R_GOT = R_AARCH64_GLOB_DAT, R_PLT = R_AARCH64_JUMP_SLOT, R_COPIED = R_AARCH64_COPY };
#endif
static const char *Bind(const Elf64_Dyn *d, uint32_t lo, uint32_t hi) {
    static char why[120]; uint64_t v[DT_NUM] = {0};
#define INSIDE(a, n) ((a) >= lo && (a) <= hi && (n) <= hi - (a))
    for(; INSIDE((uintptr_t)d, sizeof(*d)) && d->d_tag != DT_NULL; d++) if((uint64_t)d->d_tag < DT_NUM) v[d->d_tag] = d->d_un.d_val;
    if(v[DT_REL] || (v[DT_JMPREL] && v[DT_PLTREL] != DT_RELA)) return "it is not made as this program knows them";
    const Elf64_Sym *sym = AT(v[DT_SYMTAB]); const char *str = AT(v[DT_STRTAB]);
    for(int part = 0; part < 2; part++) {
        uint64_t at = v[part ? DT_JMPREL : DT_RELA], n = v[part ? DT_PLTRELSZ : DT_RELASZ];
        if(!at || !n) continue;
        if(!INSIDE(at, n)) return "it is damaged";
        for(const Elf64_Rela *r = AT(at), *end = r + n / sizeof(*r); r < end; r++) {
            uint32_t type = ELF64_R_TYPE(r->r_info); const Elf64_Sym *s = sym + ELF64_R_SYM(r->r_info); const char *name = str + s->st_name; void *a;
            if(!INSIDE((uintptr_t)s, sizeof(*s)) || !INSIDE((uintptr_t)name, 1) || !INSIDE(r->r_offset, 8)) return "it is damaged";
            if(type != R_WORD && type != R_GOT && type != R_PLT && type != R_COPIED) { sprintf(why, "a word of kind %u in it is not known", type); return why; }
            a = s->st_shndx && type != R_COPIED ? AT(s->st_value) : dlsym(RTLD_DEFAULT, strncmp(name, "host_", 5) ? name : name + 5);
            if(!a && ELF64_ST_BIND(s->st_info) != STB_WEAK) { snprintf(why, sizeof(why), "this computer's C library has no %s", name); return why; }
            if(type == R_COPIED) { if(!INSIDE(r->r_offset, s->st_size)) return "it is damaged"; memcpy(AT(r->r_offset), a, s->st_size); }
            else *(uint64_t *)AT(r->r_offset) = (uintptr_t)a + (type == R_WORD ? r->r_addend : 0);
        }
    }
    return NULL;
}
static void *LibLoad(const char *path, const void **at, uint32_t *base, uint32_t *size);
void *OsLibLoad(const char *path, const char *name, const void **at, uint32_t *base, uint32_t *size) {
    void *l; (void)name;                        /* (no reset between: it takes locks of the C library's) */
    WinPrimask++; l = LibLoad(path, at, base, size); WinPrimask--;
    return l;
}
static void *LibLoad(const char *path, const void **at, uint32_t *base, uint32_t *size) {
    Elf64_Ehdr h; Elf64_Phdr p[16]; uint32_t lo = 0xFFFFFFFFu, hi = 0; Lib *l; int f = open(path, O_RDONLY | O_CLOEXEC), i; const char *why = "not a program of MMBasic's";
    if(f < 0) { OsLog("%s: %s", path, strerror(errno)); return NULL; }
    if(pread(f, &h, sizeof(h), 0) != sizeof(h) || memcmp(h.e_ident, ELFMAG, 4) || h.e_type != ET_EXEC || h.e_machine != MACHINE || h.e_phnum > 16 ||
       pread(f, p, h.e_phnum * sizeof(p[0]), h.e_phoff) != (ssize_t)(h.e_phnum * sizeof(p[0]))) goto bad;
    for(i = 0; i < h.e_phnum; i++) if(p[i].p_type == PT_LOAD) {
        if(p[i].p_vaddr < CMM2WIN_BASE_MOD || p[i].p_vaddr + p[i].p_memsz > CMM2WIN_END || p[i].p_memsz > CMM2WIN_END - CMM2WIN_BASE_MOD) goto bad;
        if(p[i].p_vaddr < lo) lo = p[i].p_vaddr;
        if(p[i].p_vaddr + p[i].p_memsz > hi) hi = p[i].p_vaddr + p[i].p_memsz;
    }
    lo &= ~(Page - 1); hi = (hi + Page - 1) & ~(Page - 1); why = "its memory is not free";
    if(lo >= hi) goto bad;
    for(i = 0; i < 16; i++) if(Libs[i].size && lo < Libs[i].at + Libs[i].size && Libs[i].at < hi) goto bad;
    for(l = Libs; l < Libs + 15 && l->size; l++) {}
    if(l->size || mmap(AT(lo), hi - lo, PROT_READ | PROT_WRITE, MAP_FIXED | FRESH, -1, 0) == MAP_FAILED) goto bad;
    for(i = 0; i < h.e_phnum; i++) if(p[i].p_type == PT_LOAD) {
        if(p[i].p_filesz && pread(f, AT(p[i].p_vaddr), p[i].p_filesz, p[i].p_offset) != (ssize_t)p[i].p_filesz) { KeepLib(lo, hi - lo); why = "its end is missing"; goto bad; }
    }
    for(i = 0; i < h.e_phnum; i++) if(p[i].p_type == PT_DYNAMIC && (why = Bind(AT(p[i].p_vaddr), lo, hi)) != NULL) { KeepLib(lo, hi - lo); goto bad; }
    for(i = 0; i < h.e_phnum; i++) if(p[i].p_type == PT_LOAD && (p[i].p_flags & PF_X)) {
        uint32_t a = p[i].p_vaddr & ~(Page - 1), e = (p[i].p_vaddr + p[i].p_memsz + Page - 1) & ~(Page - 1);
        __builtin___clear_cache(AT(a), AT(e));
        if(mprotect(AT(a), e - a, PROT_READ | PROT_EXEC)) { why = strerror(errno); KeepLib(lo, hi - lo); goto bad; }
    }
    close(f);
    l->at = lo; l->size = hi - lo;
    *base = lo; *size = hi - lo; *at = AT(h.e_entry);
    return l;
bad:
    OsLog("%s: %s", path, why); close(f);
    return NULL;
}
void OsLibFree(void *v) { Lib *l = v; KeepLib(l->at, l->size); l->size = 0; }
void OsGuard(void *p, int on) { mprotect(AT(((uintptr_t)p + Page - 1) & ~(uintptr_t)(Page - 1)), Page, on ? PROT_NONE : PROT_READ | PROT_WRITE); }

/* ---- time ---- */
uint64_t OsMicrosOf(uint64_t ns) { return (ns - (uint64_t)Start.tv_sec * 1000000000 - Start.tv_nsec) / 1000; }        /* (Linux's monotonic clock's) */
uint64_t OsMicros(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)(t.tv_sec - Start.tv_sec) * 1000000 + (t.tv_nsec - Start.tv_nsec) / 1000;
}
int64_t OsTimeUTC(void) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); return t.tv_sec * 1000000LL + t.tv_nsec / 1000; }
int OsZoneOffset(int64_t utc) { time_t t = utc; struct tm m; return localtime_r(&t, &m) ? (int)m.tm_gmtoff : 0; }
int64_t OsCounter(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000LL + t.tv_nsec; }
int64_t OsCounterRate(void) { return 1000000000; }
void OsSleepMs(int ms) {                        /* (the tick's signal does not cut it short) */
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    t.tv_sec += ms / 1000; t.tv_nsec += ms % 1000 * 1000000L;
    if(t.tv_nsec >= 1000000000L) t.tv_nsec -= 1000000000L, t.tv_sec++;
    while(clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, NULL) == EINTR) {}
}
void OsYield(void) { sched_yield(); }
void OsRandom(void *p, int n) { for(int k = 0; k < n; ) { ssize_t g = getrandom((char *)p + k, n - k, 0); if(g > 0) k += g; } }
/* a wait for something that another thread, or the tick, tells of: a counter, and the kernel's wait for it to change */
int OsWaitFor(volatile uint32_t *n, uint32_t was, int ms) {
    struct timespec t = {ms / 1000, ms % 1000 * 1000000L};
    return *n != was || !syscall(SYS_futex, n, FUTEX_WAIT_PRIVATE, was, ms < 0 ? NULL : &t, NULL, 0);
}
void OsWake(volatile uint32_t *n) { __atomic_add_fetch(n, 1, __ATOMIC_SEQ_CST); syscall(SYS_futex, n, FUTEX_WAKE_PRIVATE, INT_MAX, NULL, NULL, 0); }
static volatile uint32_t Ticks;
void OsTickWait(void) {                         /* until the next millisecond's tick is done; at once if there was one since the last wait */
    static uint32_t seen;
    if(Ticks == seen) OsWaitFor(&Ticks, seen, 20);
    seen = Ticks;
}
void OsTickWake(void) { OsWake(&Ticks); }       /* something has come that a wait is for */
pthread_t OsThreadOf(void *(*fn)(void *), void *arg) {      /* it takes no signals but those of its own faults */
    pthread_t t = 0; sigset_t all, was; int e;
    sigfillset(&all); sigdelset(&all, SIGSEGV); sigdelset(&all, SIGBUS); sigdelset(&all, SIGFPE); sigdelset(&all, SIGILL);
    pthread_sigmask(SIG_BLOCK, &all, &was);
    if((e = pthread_create(&t, NULL, fn, arg)) != 0) OsLog("no thread: %s", strerror(e));
    pthread_sigmask(SIG_SETMASK, &was, NULL);
    return t;
}
void OsThread(void *(*fn)(void *), void *arg) { pthread_t t = OsThreadOf(fn, arg); if(t) pthread_detach(t); }
int OsKeyboardLanguage(void) {                  /* Windows' number for it, from this PC's keyboard layout or else its language */
    static const struct { const char *t; int n; } k[] = {{"us", 0x409}, {"gb", 0x809}, {"uk", 0x809}, {"de", 0x407}, {"at", 0x407}, {"ch", 0x407}, {"fr", 0x40C}, {"it", 0x410}, {"es", 0x40A}, {"latam", 0x40A}, {"be", 0x813}};
    char l[200], w[20] = ""; FILE *f = fopen("/etc/default/keyboard", "re"); const char *e = getenv("XKB_DEFAULT_LAYOUT"); int n;
    if(e && *e) snprintf(w, sizeof(w), "%.10s", e);
    if(f) { while(!*w && fgets(l, sizeof(l), f)) if(sscanf(l, "XKBLAYOUT=%*[\"]%10[a-z]", w) != 1) sscanf(l, "XKBLAYOUT=%10[a-z]", w); fclose(f); }
    if(!*w) {
        e = getenv("LC_ALL"); if(!e || !*e) e = getenv("LANG");
        if(e && !strncmp(e, "en_US", 5)) return 0x409;
        if(e) snprintf(w, sizeof(w), "%.2s", e);
    }
    n = strcspn(w, ","); w[n] = 0;
    for(unsigned i = 0; i < sizeof(k) / sizeof(k[0]); i++) if(!strcmp(w, k[i].t)) return k[i].n;
    return 0x809;
}

/* ---- the firmware's variables, put back as at a power-up by a reset: build_linux.py gathers them in sections of their own, cdata with its values, cbss zero ---- */
extern uint8_t __start_cdata[], __stop_cdata[], __start_cbss[], __stop_cbss[];
static uint8_t *DataCopy;
static void CoreSections(void) {
    uint32_t n = __stop_cdata - __start_cdata;
    DataCopy = malloc(n); memcpy(DataCopy, __start_cdata, n);
    OsLog("core data %u bytes at %p, bss %u at %p", n, __start_cdata, (uint32_t)(__stop_cbss - __start_cbss), __start_cbss);
}
static struct { uintptr_t a, b; int w; } Seg[16]; static int Segs;               /* the program's own parts, and which may be written */
static int Parts(struct dl_phdr_info *i, size_t n, void *u) {                   /* (the first is the program itself) */
    (void)n; (void)u;
    for(int k = 0; k < i->dlpi_phnum && Segs < 16; k++) if(i->dlpi_phdr[k].p_type == PT_LOAD) { Seg[Segs].a = i->dlpi_addr + i->dlpi_phdr[k].p_vaddr; Seg[Segs].b = Seg[Segs].a + i->dlpi_phdr[k].p_memsz; Seg[Segs++].w = i->dlpi_phdr[k].p_flags & PF_W ? 1 : i->dlpi_phdr[k].p_flags & PF_X ? 2 : 0; }
    return 1;
}
int WinIsConst(const void *p) { for(int k = 0; k < Segs; k++) if((uintptr_t)p >= Seg[k].a && (uintptr_t)p < Seg[k].b) return Seg[k].w != 1; return 0; }
static int IsCode(uint64_t a) { for(int k = 0; k < Segs; k++) if(a >= Seg[k].a && a < Seg[k].b) return Seg[k].w == 2; return 0; }

const uint8_t *OsResource(int id, uint32_t *size) {          /* a file that is in the program: build_linux.py puts them there */
    extern const uint64_t OwnData[];
    for(const uint64_t *d = OwnData; d[0]; d += 3) if(d[0] == (uint64_t)id) { *size = (uint32_t)d[2]; return AT(d[1]); }
    return NULL;
}
/* ---- the reset ---- */
static void Boot(void) { WinMain2(); OsFatal("The interpreter has returned."); }
static void ResetNow(void) {                    /* in the interpreter's thread, on the scrap stack */
    WinPrimask = 1; WinBasepri = 0;
    OsLog("reset");
    WinResetState();
    memcpy(__start_cdata, DataCopy, __stop_cdata - __start_cdata);
    memset(__start_cbss, 0, __stop_cbss - __start_cbss);
    for(unsigned i = 0; i < sizeof(Map) / sizeof(Map[0]); i++) if(Map[i].reset) madvise(AT(Map[i].base), Map[i].size, MADV_DONTNEED);     /* fresh pages: most of these were never touched */
    WinRegisters();
    ResetDue = ResetAsked = Sent = 0;
    WinRunOn(Boot, AT(STACK_BASE + STACK_SIZE - 64), AT(STACK_BASE));
}
static uint8_t *Scrap;                          /* a stack to reset from: the caller's is about to go */
#define SCRAP 0x40000
void OsReset(void) {
    if(WinInISR) { ResetDue = 1; return; }      /* (from a handler, a watchdog's: done as it ends) */
    Sent = 1; WinPrimask = 1;
    WinRunOn(ResetNow, Scrap + SCRAP - 64, Scrap);
}

/* ---- the interrupts ---- */
/* the reset key, from the window's thread. The interpreter is sent to the reset by the tick, for 0.3 s only from code of our own or a program's
   (not from the middle of one of the C library's), then from anywhere, also from where it has the interrupts turned off and never on again */
static uint64_t AskedAt;
void WinResetWhy(void);
void OsResetAsk(void) { OsLog("a reset is asked for"); AskedAt = OsMicros(); __sync_synchronize(); ResetAsked = 1; }
int OsResetWaits(void) { return ResetAsked; }
static int TestFault;
static void Hang(void) { WinPrimask = 1; for(;;) RELAX(); }         /* (-testfault h: nothing answers any more, but for the reset key) */
static void Waits(void) { int nobody = 1; for(;;) syscall(SYS_futex, &nobody, 0 /* FUTEX_WAIT */, 1, NULL, NULL, 0); }            /* (-testfault w: the same, in a call of Linux's that never returns) */
static void SendTo(ucontext_t *c, void (*fn)(void)) {               /* the interpreter to go on at fn, on the spare stack */
    PC(c) = (uintptr_t)fn; SP(c) = (uintptr_t)(Scrap + SCRAP / 2 - 64 - ENTRY_SP);
    sigdelset(&c->uc_sigmask, SIGTICK);
}
static void OnTick(int sig, siginfo_t *si, void *v) {
    static uint64_t due; ucontext_t *c = v; int e = errno, ms; uint64_t now = OsMicros();
    (void)sig; (void)si;
    if(WinPrimask && !(ResetAsked && now - AskedAt > 1000000)) { WinTickDue = 1; errno = e; return; }
    WinTickDue = 0;
    if(OsPinNews) { WinInISR = 15; WinPinEdges(); WinInISR = 0; }              /* (a pin has changed: not only each millisecond) */
    if(!due) due = now;
    if(now < due) { errno = e; return; }
    ms = 1 + (int)((now - due) / 1000);
    due += (uint64_t)ms * 1000;
    if(ms > 200) ms = 200;                      /* (the PC slept) */
    WinInISR = 15;
    if(!WinPrimask) WinTick(ms);                /* (else only the reset key's) */
    if(TestFault && !--TestFault) {             /* -testfault: 3 s after the start, to try what follows one */
        const char *w = OsOptionText("testfault");
        if(*w == 'h' || *w == 'w') { SendTo(c, *w == 'h' ? Hang : Waits); WinInISR = 0; errno = e; return; }
        if(*w == 'i') { volatile uintptr_t nowhere = 0x10; *(volatile int *)nowhere = 0; }
        PC(c) = 0x20;
    }
    WinInISR = 0;
    if(ResetAsked && !ResetDue && (PC(c) < 0x100000000ull || now - AskedAt > 300000)) { WinResetWhy(); ResetDue = 1; }
    if(ResetDue && !Sent) { SendTo(c, OsReset); WinPrimask = Sent = 1; }
    Ticks++;                                    /* (a wait in this thread, OsTickWait's, ends with the signal itself) */
    errno = e;
}
void WinTickNow(void) { syscall(SYS_tgkill, getpid(), MainId, SIGTICK); }       /* interrupts are on again, and one was due meanwhile */

/* ---- a fault: where, for the log; then MMBasic starts again and says so, as the CMM2 does ---- */
static int Peek(uint64_t at, void *to, int n) {                     /* what is there, or 0: nothing is */
    struct iovec l = {to, n}, r = {(void *)(uintptr_t)at, n};
    return process_vm_readv(getpid(), &l, 1, &r, 1, 0) == n;
}
static uint32_t CrashAt[3];                     /* where, the caller, the address that was wrong */
static void Crashed(void) { WinCrash(CrashAt[0], CrashAt[1], CrashAt[2]); }
/* A program that uses address 0 and a little above: on the CMM2 that is memory (the ITCM RAM), so a pointer that was never set does no harm there, and some of the
   ported programs have one. Linux lets nothing be there. The instruction is given 128 KB of memory of its own instead (LowMemory in the processor's file) */
uint8_t *LowRam;
void OsLowClear(void) { if(LowRam) memset(LowRam, 0, 0x20000); }
static int LowRoom(void) { return LowRam || (LowRam = OsAlloc(0x20000)); }
static int Where(uint64_t pc, char *m) {        /* " in NAME.so+1234" */
    Dl_info d;
    if(pc < 0x100000000ull || !dladdr((void *)(uintptr_t)pc, &d) || !d.dli_fname) return 0;
    const char *b = strrchr(d.dli_fname, '/');
    return sprintf(m, " in %.60s+%llX", b ? b + 1 : d.dli_fname, (unsigned long long)(pc - (uintptr_t)d.dli_fbase));
}
int WinCSubFault(int isr, const unsigned long long *regs, uint32_t at, int write); void WinCSubFaulted(void);
#include PROCESSOR
static void Fault(int sig, siginfo_t *si, void *v) {
    static volatile int once; char m[1500]; int n, isr = WinInISR != 0, access = sig == SIGSEGV || sig == SIGBUS, full = 0; ucontext_t *c = v;
    int ours = syscall(SYS_gettid) == MainId; uint64_t at = access ? (uint64_t)(uintptr_t)si->si_addr : 0;
    if(ours) {
        if(sig == SIGTRAP && LowDone(c, isr)) return;
        if(sig == SIGSEGV && at < 0x10000 && PC(c) >= 0x10000 && WinAppRuns(SP(c), isr) && LowRoom() && LowMemory(c, (uint32_t)at, isr)) return;
        uint32_t g = WinAppGuard(); if(g) g = (g + Page - 1) & ~(Page - 1);
        if(sig == SIGSEGV && g && at >= g && at < g + Page) {
            full = 1;
            if(SP(c) > g + 0x20000ull && WinAppRuns(SP(c), isr)) { mprotect(AT(g), Page, PROT_READ | PROT_WRITE); return; }       /* (a program that fills its own stack with a pattern: not a full one) */
        }
        if(sig == SIGFPE && Divide(c)) return;
        if(access) {                            /* a CSUB's wild address: a BASIC error (win/csub.c), and MMBasic goes on */
            unsigned long long r[32]; Registers(c, r);
            if(WinCSubFault(isr, r, (uint32_t)at, Writes(c))) { SP(c) = ((SP(c) - 256) & ~15ull) - ENTRY_SP; PC(c) = (uintptr_t)WinCSubFaulted; return; }
        }
    }
    if(__atomic_add_fetch(&once, 1, __ATOMIC_SEQ_CST) > 1) _exit(4);
    if(ours) WinPrimask = 1;
    n = sprintf(m, "fault %d at %08llX", sig, (unsigned long long)PC(c));
    n += Where(PC(c), m + n);
    if(full) n += sprintf(m + n, " (a stack is full)");
    if(access) n += sprintf(m + n, " %s %llX", Writes(c) ? "writing" : "reading", (unsigned long long)at);
    n += sprintf(m + n, "%s\n", isr ? " (interrupt)" : "");
    { unsigned long long r[32]; int k = Registers(c, r); for(int i = 0; i < k; i++) n += sprintf(m + n, " %s %llx", RegisterName(i), r[i]); }
    n += sprintf(m + n, "\n calls:");
    CrashAt[0] = (uint32_t)PC(c); CrashAt[1] = 0; CrashAt[2] = access && !full ? (uint32_t)at : 0xFFFFFFFFu;
    uint64_t sp = SP(c) & ~7ull, w;
    for(int i = 0, k = 0; i < 1500 && k < 24 && Peek(sp + i * 8, &w, 8); i++) {   /* what on the stack looks like a return address */
        if((IsCode(w) || (w > CMM2WIN_BASE_MOD && w < CMM2WIN_END)) && IsReturn(w)) {
            if(!k) CrashAt[1] = (uint32_t)w;
            n += sprintf(m + n, " %llX", (unsigned long long)w); k++;
        }
    }
    OsLog("%s", m);
    if(!ours) OsFatal(m);                       /* a helper of the layer's own: nothing to start again */
    once = 0;
    WinInISR = 0;
    SendTo(c, Crashed);
}
void OsThrowTest(void) {}

/* ---- the start ---- */
static void Handler(int sig, void (*fn)(int, siginfo_t *, void *), int flags) {
    struct sigaction a; memset(&a, 0, sizeof(a));
    a.sa_sigaction = fn; a.sa_flags = SA_SIGINFO | SA_ONSTACK | flags; sigemptyset(&a.sa_mask);
    if(fn == Fault) sigaddset(&a.sa_mask, SIGTICK);
    sigaction(sig, &a, NULL);
}
#define ISR_SIZE 0x100000
static void *Interpreter(void *arg) {
    stack_t s = {.ss_sp = OsAlloc(ISR_SIZE), .ss_size = ISR_SIZE}; sigset_t on; int id;     /* (the handlers' stack) */
    struct { union sigval v; int signo, notify; pid_t tid; char pad[64]; } e; struct itimerspec each = {{0, 1000000}, {0, 1000000}};
    (void)arg;
    MainId = syscall(SYS_gettid);
    sigaltstack(&s, NULL);
    sigemptyset(&on); sigaddset(&on, SIGTICK); pthread_sigmask(SIG_UNBLOCK, &on, NULL);
    setpriority_self(-10);
    memset(&e, 0, sizeof(e)); e.signo = SIGTICK; e.notify = SIGEV_THREAD_ID; e.tid = MainId;
    if(syscall(SYS_timer_create, CLOCK_MONOTONIC, &e, &id) || syscall(SYS_timer_settime, id, 0, &each, NULL)) OsFatal("Linux gives no timer.");
    WinRunOn(Boot, AT(STACK_BASE + STACK_SIZE - 64), AT(STACK_BASE));
    return NULL;
}
/* ended from outside (the terminal's window closed, a log-out, kill): the terminal and a Raspberry Pi's pins are still put right, by a thread, as a signal itself may do little */
static sem_t EndSem; static volatile int EndSig;
static void Ended(int s) { EndSig = s; sem_post(&EndSem); }
static void *Ender(void *u) { (void)u; while(sem_wait(&EndSem)) {} OsExit(128 + EndSig); return NULL; }

int main(int argc, char **argv) {
    /* Linux puts the heap and libraries somewhere else each time, and its heap might come to lie where the CMM2 has its memory: this turns that off, for this program */
    int p = personality(0xFFFFFFFF);
    if(p >= 0 && !(p & ADDR_NO_RANDOMIZE) && !getenv("MMBASIC_STARTED") && personality(p | ADDR_NO_RANDOMIZE) >= 0) { setenv("MMBASIC_STARTED", "1", 1); execv("/proc/self/exe", argv); }
    unsetenv("MMBASIC_STARTED"); prctl(PR_SET_NAME, "mmbasic");         /* (started again it is called "exe" in the lists of programs) */
    OsArgc = argc; OsArgv = argv; Page = sysconf(_SC_PAGESIZE);
    clock_gettime(CLOCK_MONOTONIC, &Start);
    const char *lg = OsOptionText("log");
    if(lg) LogFile = open(*lg ? lg : "mmbasic.log", O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    { int OsMenu(void); if(OsMenu()) return 0; }
    if(OsOptionText("testfault")) TestFault = 3000;
    dl_iterate_phdr(Parts, NULL);
    MemoryMap();
    CoreSections();
    Scrap = OsAlloc(SCRAP);
    signal(SIGPIPE, SIG_IGN);
    sem_init(&EndSem, 0, 0); signal(SIGTERM, Ended); signal(SIGHUP, Ended); signal(SIGINT, Ended); OsThread(Ender, NULL);
    Handler(SIGTICK, OnTick, SA_RESTART);
    static const int bad[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP};
    for(unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) Handler(bad[i], Fault, SA_NODEFER);
    { extern void NetInit(void); NetInit(); }
    WinResetState();
    int win = !OsOptionText("console") || OsOptionText("window");
    if(win) OsWindowOpen();
    if(win && !OsWindowThere()) {
        if(!isatty(0) || !isatty(1)) OsFatal("There is no desktop to open a window on. In a terminal, MMBasic works without one.");
        printf("There is no desktop to open a window on: MMBasic is in this terminal.\n"); fflush(stdout); NoWindow = 1; win = 0;
    }
    OsSoundOpen(); OsSoundKeepOpen();
    OsConsoleStart();
    pthread_t t; sigset_t s;
    sigemptyset(&s); sigaddset(&s, SIGTICK); pthread_sigmask(SIG_BLOCK, &s, NULL);      /* (only the interpreter's thread takes it) */
    if(pthread_create(&t, NULL, Interpreter, NULL)) OsFatal("Linux gives no thread.");
    if(win) { OsHomeDir(); OsWindowRun(); }      /* (drive A:, made at the first start: one would look for it) */
    pthread_join(t, NULL);
    return 0;
}
