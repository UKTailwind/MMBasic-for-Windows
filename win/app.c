/* Loadable programs (RUN "name.app") and modules for core/Src/Loader.c: 64-bit images made by sdk/build.py from the CMM2's own sources,
   with the CMM2's own services table (core/Inc/cmm2img.h). A program or a USER module is a Windows DLL that exports its head
   (cmm2win.h); MMBasic's own modules (SQL, speech, fonts...) are in the exe, each with its variables in sections of its own,
   which are put back to their first values each time one starts. */
#include "MMBasic_Includes.h"
#include "Hardware_Includes.h"
#include "Loader.h"
#include "app.h"
#include "cmm2win.h"
#include "ltdc.h"
#include "os.h"
#include "hw.h"

/* ---- on the program's stack and back ---- */
void WinRunOn(void (*fn)(void), void *top, void *low);
static jmp_buf Back; static int Code; static int (*Entry)(cmm2img_start *); static cmm2img_start *Start;
static void Go(void) { Code = Entry(Start); longjmp(Back, 1); }
#define UNDER 0x10000                           /* below a stack's guard page: room for Windows to report that it was met */
static uint32_t StackIs, GuardAt;
int LoaderCall(void *entry, cmm2img_start *start, uint32_t top) {
    void *guard = (void *)(uintptr_t)((top - StackIs + UNDER + 0xFFF) & ~0xFFFu);
    Entry = (int (*)(cmm2img_start *))entry; Start = start; Code = 0;
    OsGuard(guard, 1); GuardAt = (uint32_t)(uintptr_t)guard;
    if(setjmp(Back) == 0) WinRunOn(Go, (void *)(uintptr_t)top, (char *)guard + 0x1000);        /* (Windows raises nothing for a guard page it takes for the stack's own) */
    OsGuard(guard, 0); GuardAt = 0;
    return Code;
}
void ld_leave(int code) { Code = code; longjmp(Back, 1); }
int WinInApp(void) { return WinSP() - LOADER_BASE < LOADER_SIZE; }
int WinAppRuns(uint64_t sp, int isr) { return LoaderActive && (isr || sp - LOADER_BASE < LOADER_SIZE); }     /* (os.c, at a fault) */
uint32_t WinAppGuard(void) { return GuardAt; }
uint32_t WinAppStack(uint32_t asked) { uint32_t n = (asked ? asked : CMM2IMG_STACK) * 4 + 2 * UNDER; return StackIs = n < 0x100000 ? 0x100000 : (n + 0xFFFF) & ~0xFFFFu; }

/* ---- the exe's own: win/builtin.h, made by build.py from what is linked ---- */
typedef struct { const char *name; const cmm2win_header *head; char *text, *textend, *data, *dataend, *bss, *bssend; } Own;
#include "builtin.h"
#define OWNS ((int)(sizeof(Owns) / sizeof(Owns[0])) - 1)
static char *First[OWNS + 1];                   /* their variables' first values */
static cmm2xip_header OwnHead[OWNS + 1];
static void Ext(const cmm2win_header *w) { if(w->has & 1) *w->ext = WinHwServices(); }
static cmm2xip_header *OwnStart(int k) {
    const Own *o = &Owns[k]; cmm2xip_header *x = &OwnHead[k]; uint32_t n = o->dataend - o->data;
    if(!First[k] && n) { First[k] = OsAlloc(n); memcpy(First[k], o->data, n); }
    if(n) memcpy(o->data, First[k], n);
    memset(o->bss, 0, o->bssend - o->bss);
    Ext(o->head);
    memset(x, 0, sizeof(*x));
    memcpy(x->magic, CMM2XIP_MAGIC, 8);
    x->api_version = o->head->api_version; x->entry = (uint32_t)(uintptr_t)o->head->entry;
    x->data_start = x->data_end = (uint32_t)(uintptr_t)o->text; x->data_load = (uint32_t)(uintptr_t)o->textend;
    x->stack_size = o->head->stack_size; x->heap_min = o->head->heap_min;
    return x;
}
static int OwnFind(const char *fname, int kind) {       /* by the file's name: A:/sql/sql.mod is sql */
    const char *b = fname, *p; int n;
    for(p = fname; *p; p++) if(*p == '/' || *p == '\\' || *p == ':') b = p + 1;
    for(n = 0; b[n] && b[n] != '.'; n++) {}
    for(int k = 0; k < OWNS; k++) if((int)strlen(Owns[k].name) == n && !strncasecmp(Owns[k].name, b, n) && Owns[k].head->kind == kind) return k;
    return -1;
}
char *WinAppName(char *fname) {                  /* one of the exe's own, wherever it is asked for: its settings are kept in its folder on drive A: */
    static char s[80]; int k = OwnFind(fname, CMM2IMG_KIND_APP);
    if(k >= 0) snprintf(s, sizeof(s), "A:/%s/%s.app", Owns[k].name, Owns[k].name);
    return k >= 0 ? s : fname;
}
/* ---- files ---- */
int FatWindowsPath(const char *p, char *os);
static struct { void *lib; cmm2xip_header x; void *stack, *heap; } Lib[LOADER_MODS + 1];       /* the modules' slots, and the program's */
#define APP LOADER_MODS
static void Drop(int s) { if(Lib[s].lib) OsLibFree(Lib[s].lib); Lib[s].lib = NULL; }
static uint32_t Crc(uint32_t c, const uint8_t *p, uint32_t n) {
    static uint32_t t[256];
    if(!t[1]) for(int i = 0; i < 256; i++) { uint32_t v = i; for(int k = 0; k < 8; k++) v = v & 1 ? v >> 1 ^ 0xEDB88320u : v >> 1; t[i] = v; }
    for(c = ~c; n--; ) c = c >> 8 ^ t[(c ^ *p++) & 255];
    return ~c;
}
static const cmm2xip_header *FileLoad(int s, char *fname, cmm2img_header *h, int kind) {
    static char os[1200]; unsigned char b[0x200]; UINT n = 0; int f, pe = 0; const cmm2win_header *w; uint32_t base = 0, size = 0;
    f = FindFreeFileNbr();
    if(!BasicFileOpen(fname, f, FA_READ)) return NULL;
    memset(b, 0, sizeof(b));
    f_read(FileTable[f].fptr, b, sizeof(b), &n);
    if(b[0] == 'M' && b[1] == 'Z') { uint32_t at = *(uint32_t *)(b + 0x3C); if(at < sizeof(b) - 92 && !memcmp(b + at, "PE\0\0", 4) && *(uint16_t *)(b + at + 4) == 0x8664) pe = at + 88; }
    int elf = !memcmp(b, "\177ELF\2", 5) ? *(uint16_t *)(b + 18) : 0;    /* (Linux's: which processor's) */
#ifdef __linux__
#ifdef __aarch64__
#define OWN_ELF 183
#else
#define OWN_ELF 62
#endif
    if(pe) error("This $ is for MMBasic for Win" "dows, not Linux", kind == CMM2IMG_KIND_APP ? "program" : "module");
    if(elf == OWN_ELF) pe = 48;
    else if(elf) error("This $ is for another processor", kind == CMM2IMG_KIND_APP ? "program" : "module");
#else
    if(elf) error("This $ is for MMBasic for Linux, not Windows", kind == CMM2IMG_KIND_APP ? "program" : "module");
#endif
    if(pe) {                                    /* whole? a word of the header (the checksum; Linux's, the flags) is the file's CRC-32, that word as 0 (tools/sdk/build.py) */
        uint32_t want = *(uint32_t *)(b + pe), crc; static uint8_t more[0x10000];
        memset(b + pe, 0, 4);
        for(crc = Crc(0, b, n); f_read(FileTable[f].fptr, more, sizeof(more), &n) == FR_OK && n; ) crc = Crc(crc, more, n);
        if(crc != want) { FileClose(f); if(kind == CMM2IMG_KIND_APP) error("The program file is damaged"); error("$ is damaged", fname); }
    }
    FileClose(f);
    if(!pe) {
        if(!memcmp(b, CMM2IMG_MAGIC, 8)) error("This $ is for the CMM2, not MMBasic for Windows", kind == CMM2IMG_KIND_APP ? "program" : "module");
        if(!memcmp(b, "PICOIMG", 8)) error("This $ is for the PicoMite, not MMBasic for Windows", kind == CMM2IMG_KIND_APP ? "program" : "module");
        error(kind == CMM2IMG_KIND_APP ? "Not a loadable program" : "Not a module");
    }
    f = FatWindowsPath(fname, os);
    if(f || (Lib[s].lib = OsLibLoad(os, "cmm2_app", (const void **)&w, &base, &size)) == NULL) error("Windows cannot load $", fname);
    if(w == NULL || memcmp(w->magic, CMM2WIN_MAGIC, 8) || w->kind != kind) { Drop(s); error(kind == CMM2IMG_KIND_APP ? "Not a loadable program" : "Not a module"); }
    if(w->api_version > CMM2IMG_API_VERSION) { Drop(s); if(kind == CMM2IMG_KIND_APP) error("Needs a newer firmware"); error("$ needs a newer firmware", fname); }
    Ext(w);
    cmm2xip_header *x = &Lib[s].x;
    memset(x, 0, sizeof(*x));
    x->api_version = w->api_version; x->entry = (uint32_t)(uintptr_t)w->entry; x->data_start = x->data_end = base; x->data_load = base + size;
    x->stack_size = w->stack_size; x->heap_min = w->heap_min;
    h->flags = w->flags;
    return x;
}
static void Head(cmm2img_header *h, const cmm2xip_header *x) { h->api_version = x->api_version; h->stack_size = x->stack_size; h->heap_min = x->heap_min; }
const cmm2xip_header *WinAppLoad(char *fname, cmm2img_header *h) {
    const cmm2xip_header *x;
    int own = OwnFind(fname, CMM2IMG_KIND_APP);
    Drop(APP); OsLowClear();
    if(own >= 0) { h->flags = Owns[own].head->flags; x = OwnStart(own); }
    else x = FileLoad(APP, fname, h, CMM2IMG_KIND_APP);
    if(x == NULL) error("Cannot find $", fname);
    Head(h, x); h->stack_size = WinAppStack(h->stack_size);
    return x;
}
void WinAppDone(void) { WinAppMouse = 0; Drop(APP); WinHwDone(); WinPrimask = 0; }       /* (interrupts on, had it turned them off) */
const cmm2xip_header *WinModLoad(int slot, char *fname, cmm2img_header *h) {
    const cmm2xip_header *x;
    int own = slot == LOADER_MOD_USER ? -1 : OwnFind(fname, CMM2IMG_KIND_MODULE);
    Drop(slot);
    x = own >= 0 ? OwnStart(own) : FileLoad(slot, fname, h, CMM2IMG_KIND_MODULE);
    if(x == NULL) error("Cannot find $", fname);
    Head(h, x);
    return x;
}
void *WinModMemory(int slot, uint32_t size, int which) {
    void **p = which ? &Lib[slot].heap : &Lib[slot].stack;
    if(*p) OsFree(*p);
    return *p = OsAlloc(size);
}
void WinModFree(int slot) {
    if(Lib[slot].stack) OsFree(Lib[slot].stack);
    if(Lib[slot].heap) OsFree(Lib[slot].heap);
    Lib[slot].stack = Lib[slot].heap = NULL;
    Drop(slot);
}
void WinAppReset(void) { for(int s = 0; s < LOADER_MODS; s++) WinModFree(s); Drop(APP); }
