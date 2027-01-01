/* Windows: the memory map, the clock, the interrupts and the reset. No CMM2 header is included here.

   The program is linked at a low address and its memory put where the CMM2 has it, so that the source's 32-bit addresses
   hold. The chip's registers are plain memory: a write to one does nothing by itself.

   Interrupts: the interpreter runs in one thread, and "interrupts" in another, which wakes every millisecond, stops the
   interpreter's thread, runs the firmware's handlers and lets it go on. So a handler always runs to its end between two
   instructions of the program, as on the ARM, and the source's reasoning about what an interrupt can change holds.
   __disable_irq() sets WinPrimask, which this looks at once the thread has stopped. A handler must not ask Windows for
   anything that takes a lock the stopped thread may hold: no heap, no files, no printf. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include "cmm2win.h"
#include "os.h"

volatile uint32_t WinPrimask = 1, WinBasepri = 0, WinInISR = 0;
void WinRunOn(void (*fn)(void), void *stacktop, void *stacklimit);
int OsArgc; char **OsArgv;
static HANDLE MainThread;
static volatile LONG ResetDue, ResetAsked, Stopped, Sent;  /* Sent: to the reset, 1 on its way, 2 it is there */
static LARGE_INTEGER QpcFreq, QpcStart;
static FILE *Log;

#define STACK_BASE 0x21000000u
#define STACK_SIZE 0x400000u

static const struct { uint32_t base, size; int reset; } Map[] = {
    {0x1FF10000, 0x10000, 0},                   /* the chip's number and its converters' calibration */
    {0x20000000, 0x20000, 0},                   /* DTCM (the firmware's variables are in the exe) */
    {STACK_BASE, STACK_SIZE, 0},                /* the interpreter's stack */
    {0x24000000, 0x80000, 0},                   /* AXI SRAM */
    {0x30000000, 0x48000, 0},                   /* D2 RAM */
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

void OsLog(const char *fmt, ...) {
    va_list ap;
    if(!Log) return;
    fprintf(Log, "%10.3f ", OsMicros() / 1000.0);
    va_start(ap, fmt); vfprintf(Log, fmt, ap); va_end(ap);
    fputc('\n', Log); fflush(Log);
}
void OsFatal(const char *msg) {
    OsLog("fatal: %s", msg);
    if(OsOptionText("console")) { fprintf(stderr, "%s\n", msg); fflush(stderr); }
    else MessageBoxA(NULL, msg, "MMBasic", MB_OK | MB_ICONERROR);
    ExitProcess(3);
}
void OsExit(int code) {
    Stopped = 1;
    if(Log) fflush(Log);
    ExitProcess(code);
}
const char *OsOptionText(const char *name) {
    for(int i = 1; i < OsArgc; i++)
        if(OsArgv[i][0] == '-' && !_stricmp(OsArgv[i] + 1, name)) return i + 1 < OsArgc && OsArgv[i + 1][0] != '-' ? OsArgv[i + 1] : "";
    return NULL;
}

/* the flash, 2 MB, and the backup RAM, which the CMM2's battery keeps (VAR SAVE): files, mapped where the CMM2 has them, so that what is written is kept at
   once. With another MMBasic running they are that one's, and this one has copies of its own that are not kept */
static void KeepPath(char *p, const char *home, const char *own);
static void Kept(const char *p, uint32_t at, uint32_t size) {
    WCHAR w[1200]; HANDLE f, m = NULL; LARGE_INTEGER n; void *is = NULL, *want = (void *)(uintptr_t)at;
    MultiByteToWideChar(CP_UTF8, 0, p, -1, w, 1200);
    f = CreateFileW(w, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, strstr(p, ".mmbasic.") ? FILE_ATTRIBUTE_HIDDEN : FILE_ATTRIBUTE_NORMAL, NULL);
    if(f != INVALID_HANDLE_VALUE) {
        GetFileSizeEx(f, &n);
        if(n.QuadPart != size) {
            uint8_t *b = malloc(size); DWORD g;
            memset(b, 0xFF, size);
            SetFilePointer(f, 0, NULL, FILE_BEGIN); WriteFile(f, b, size, &g, NULL); SetEndOfFile(f);
            free(b);
        }
        if((m = CreateFileMappingW(f, NULL, PAGE_READWRITE, 0, 0, NULL)) != NULL) is = MapViewOfFileEx(m, FILE_MAP_WRITE, 0, 0, 0, want);
    } else {
        f = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if(f != INVALID_HANDLE_VALUE && (m = CreateFileMappingW(f, NULL, PAGE_WRITECOPY, 0, 0, NULL)) != NULL) is = MapViewOfFileEx(m, FILE_MAP_COPY, 0, 0, 0, want);
    }
    if(!is) {
        char t[80];
        OsLog("%s: error %lu", p, GetLastError());
        if(!VirtualAlloc(want, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) { sprintf(t, "The memory at %08X is not free.", at); OsFatal(t); }
        memset(want, 0xFF, size);
    }
}
static void FlashMap(void) {
    char p[1300]; const char *o = OsOptionText("flash");
    if(o && *o) snprintf(p, sizeof(p), "%s", o); else KeepPath(p, ".mmbasic.flash", "flash.bin");
    Kept(p, 0x08000000, 0x200000);
    KeepPath(p, ".mmbasic.vars", "vars.bin"); Kept(p, 0x38800000, 0x10000);
}
static void KeepRoom(int on);
/* OPTION MEMORY LARGE's three parts: their addresses are kept from the start, the memory is there only while it is asked for */
static int LargeKept;
int OsLargeMemory(uint32_t a, uint32_t na, uint32_t b, uint32_t nb, uint32_t c, uint32_t nc) {
    if(!LargeKept) return 0;
    VirtualFree((void *)(uintptr_t)OS_LARGE, OS_LARGE_END - OS_LARGE, MEM_DECOMMIT);
    if(!na) return 0;
    if(VirtualAlloc((void *)(uintptr_t)a, na, MEM_COMMIT, PAGE_READWRITE) && VirtualAlloc((void *)(uintptr_t)b, nb, MEM_COMMIT, PAGE_READWRITE) &&
       VirtualAlloc((void *)(uintptr_t)c, nc, MEM_COMMIT, PAGE_READWRITE)) return 1;
    VirtualFree((void *)(uintptr_t)OS_LARGE, OS_LARGE_END - OS_LARGE, MEM_DECOMMIT);
    return 0;
}
static void KeepPath(char *p, const char *home, const char *own) {      /* a file kept from one run to the next */
    const char *h = OsOptionText("home"), *l = getenv("LOCALAPPDATA");
    if(h && *h) { snprintf(p, 1200, "%s\\%s", OsHomeDir(), home); return; }
    snprintf(p, 1200, "%s\\MMBasic", l ? l : "."); OsMkdir(p); strcat(p, "\\"); strcat(p, own);
}
FILE *OsSettings(int write) {
    char p[1300]; WCHAR w[1300];
    KeepPath(p, ".mmbasic.settings", "settings.txt");
    MultiByteToWideChar(CP_UTF8, 0, p, -1, w, 1300);
    return _wfopen(w, write ? L"w" : L"r");
}
static void MemoryMap(void) {
    int local; char m[160];
    if(((uintptr_t)&local | (uintptr_t)&Map | (uintptr_t)GetModuleHandleW(NULL)) >> 32)
        OsFatal("Windows has put this program above 4 GB, where it cannot run.\n"
                "Windows Security, App & browser control, Exploit protection: set \"Force randomisation for images\" to off for it.");
    for(unsigned i = 0; i < sizeof(Map) / sizeof(Map[0]); i++)
        if(VirtualAlloc((void *)(uintptr_t)Map[i].base, Map[i].size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) != (void *)(uintptr_t)Map[i].base) {
            sprintf(m, "The memory at %08X is not free (error %lu).", Map[i].base, GetLastError());
            OsFatal(m);
        }
    KeepRoom(1);
    LargeKept = VirtualAlloc((void *)(uintptr_t)OS_LARGE, OS_LARGE_END - OS_LARGE, MEM_RESERVE, PAGE_NOACCESS) != NULL;
    FlashMap();
    WinRegisters();
    /* MM.INFO(ID): 12 bytes made from the number Windows gives the PC, which they do not show */
    WCHAR g[64] = L""; DWORD n = sizeof(g); uint64_t a = 14695981039346656037ull; uint8_t *id = (uint8_t *)0x1FF1E800;
    RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, g, &n);
    for(int i = 0; i < 12; i++) { for(int k = 0; g[k]; k++) a = (a ^ (g[k] + i)) * 1099511628211ull; id[i] = (uint8_t)(a >> 32); }
    *(uint16_t *)0x1FF1E820 = 12000; *(uint16_t *)0x1FF1E840 = 16000; *(uint16_t *)0x1FF1E860 = 24000;
}

/* a page or more below 4 GB: ordinary allocations could one day be above it */
void *OsAlloc(uint32_t size) {
    static uint32_t next = 0x68000000;      /* (above the programs' own: Memory.h's LOADER_BASE) */
    size = (size + 0xFFFF) & ~0xFFFFu;
    for(int tries = 0; tries < 20000; tries++) {
        uint32_t at = next;
        next += size;
        if(next > OS_LARGE || next < at) next = 0x68000000;
        void *p = VirtualAlloc((void *)(uintptr_t)at, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if(p) return p;
    }
    return NULL;
}
/* a program's or a module's file (win/app.c): a DLL, linked for a place below 2 GB that is kept free for it */
static void *KeptFree;
static void KeepRoom(int on) {
    if(KeptFree) VirtualFree(KeptFree, 0, MEM_RELEASE);
    KeptFree = on ? VirtualAlloc((void *)(uintptr_t)CMM2WIN_BASE_MOD, CMM2WIN_END - CMM2WIN_BASE_MOD, MEM_RESERVE, PAGE_NOACCESS) : NULL;
}
void *OsLibLoad(const char *path, const char *name, const void **at, uint32_t *base, uint32_t *size) {
    WCHAR w[1200]; HMODULE m; UINT old;
    MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1200);
    for(WCHAR *p = w; *p; p++) if(*p == '/') *p = '\\';
    if((m = GetModuleHandleW(w)) != NULL) while(FreeLibrary(m) && GetModuleHandleW(w)) {}
    KeepRoom(0);
    old = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    m = LoadLibraryExW(w, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!m) OsLog("%s: error %lu", path, GetLastError());
    SetErrorMode(old);
    if(!m) { KeepRoom(1); return NULL; }
    IMAGE_NT_HEADERS *h = (IMAGE_NT_HEADERS *)((char *)m + ((IMAGE_DOS_HEADER *)m)->e_lfanew);
    if((uintptr_t)m + h->OptionalHeader.SizeOfImage > 0x80000000u) { OsLog("%s: loaded at %p", path, (void *)m); FreeLibrary(m); return NULL; }
    *base = (uint32_t)(uintptr_t)m; *size = h->OptionalHeader.SizeOfImage; *at = (const void *)GetProcAddress(m, name);
    return m;
}
void OsLibFree(void *m) { FreeLibrary(m); }
void OsFree(void *p) { if(p) VirtualFree(p, 0, MEM_RELEASE); }

uint64_t OsMicros(void) {
    LARGE_INTEGER n;
    QueryPerformanceCounter(&n);
    uint64_t d = n.QuadPart - QpcStart.QuadPart, f = QpcFreq.QuadPart;
    return d / f * 1000000 + d % f * 1000000 / f;
}
int64_t OsTimeUTC(void) {
    FILETIME ft; ULARGE_INTEGER u;
    GetSystemTimePreciseAsFileTime(&ft);
    u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    return (int64_t)(u.QuadPart / 10) - 11644473600000000LL;
}
int OsZoneOffset(int64_t utc) {
    ULARGE_INTEGER u, l; FILETIME ft; SYSTEMTIME a, b;
    u.QuadPart = (uint64_t)(utc + 11644473600LL) * 10000000;
    ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart;
    if(!FileTimeToSystemTime(&ft, &a) || !SystemTimeToTzSpecificLocalTime(NULL, &a, &b) || !SystemTimeToFileTime(&b, &ft)) return 0;
    l.LowPart = ft.dwLowDateTime; l.HighPart = ft.dwHighDateTime;
    return (int)((int64_t)(l.QuadPart - u.QuadPart) / 10000000);
}
int OsKeyboardLanguage(void) { return LOWORD(GetKeyboardLayout(0)); }
static HANDLE TickEvent;
void OsTickWait(void) { WaitForSingleObject(TickEvent, 20); }  /* until the next millisecond's tick is done */
void OsTickWake(void) { SetEvent(TickEvent); }                    /* something has come that a wait is for */
void OsSleepMs(int ms) { Sleep(ms); }
void OsYield(void) { SwitchToThread(); }
void OsRandom(void *p, int n) { BCryptGenRandom(NULL, p, n, BCRYPT_USE_SYSTEM_PREFERRED_RNG); }

/* ---- the firmware's variables, put back as at a power-up by a reset: the CMM2's object files keep them in sections of
   their own (build.sh), .cdata with its values, .cbss zero ---- */
static struct { uint8_t *at; uint32_t size; } CoreData, CoreBss;
static uint8_t *DataCopy;
static void CoreSections(void) {
    uint8_t *b = (uint8_t *)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS *h = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(h);
    for(int i = 0; i < h->FileHeader.NumberOfSections; i++) {
        if(!memcmp(s[i].Name, ".cdata", 7)) { CoreData.at = b + s[i].VirtualAddress; CoreData.size = s[i].Misc.VirtualSize; }
        if(!memcmp(s[i].Name, ".cbss", 6)) { CoreBss.at = b + s[i].VirtualAddress; CoreBss.size = s[i].Misc.VirtualSize; }
    }
    if(!CoreData.at || !CoreBss.at) OsFatal("The program's data sections are missing.");
    DataCopy = VirtualAlloc(NULL, CoreData.size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    memcpy(DataCopy, CoreData.at, CoreData.size);
    OsLog("core data %u bytes at %p, bss %u at %p", CoreData.size, CoreData.at, CoreBss.size, CoreBss.at);
}

int WinIsConst(const void *p) {
    uint8_t *b = (uint8_t *)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS *h = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(h);
    DWORD o = (DWORD)((const uint8_t *)p - b);
    if((const uint8_t *)p < b || o >= h->OptionalHeader.SizeOfImage) return 0;
    for(int i = 0; i < h->FileHeader.NumberOfSections; i++)
        if(o >= s[i].VirtualAddress && o < s[i].VirtualAddress + s[i].Misc.VirtualSize) return !(s[i].Characteristics & IMAGE_SCN_MEM_WRITE);
    return 1;
}

/* ---- the reset ---- */
static void Boot(void) { WinMain2(); OsFatal("The interpreter has returned."); }
static void ResetNow(void) {                    /* in the interpreter's thread, on the scrap stack */
    WinPrimask = 1; WinBasepri = 0;
    OsLog("reset");
    WinResetState();
    memcpy(CoreData.at, DataCopy, CoreData.size);
    memset(CoreBss.at, 0, CoreBss.size);
    for(unsigned i = 0; i < sizeof(Map) / sizeof(Map[0]); i++)
        if(Map[i].reset) {                      /* fresh pages: most of these were never touched */
            VirtualFree((void *)(uintptr_t)Map[i].base, Map[i].size, MEM_DECOMMIT);
            VirtualAlloc((void *)(uintptr_t)Map[i].base, Map[i].size, MEM_COMMIT, PAGE_READWRITE);
        }
    WinRegisters();
    ResetDue = ResetAsked = Sent = 0;
    WinRunOn(Boot, (void *)(uintptr_t)(STACK_BASE + STACK_SIZE - 64), (void *)(uintptr_t)STACK_BASE);
}
static uint8_t *Scrap;                          /* a stack to reset from: the caller's is about to go */
#define SCRAP 0x40000
void OsReset(void) {
    if(WinInISR) { ResetDue = 1; return; }      /* (from a handler, a watchdog's: the interrupt thread does it) */
    Sent = 2; WinPrimask = 1;
    WinRunOn(ResetNow, Scrap + SCRAP - 64, Scrap);
}

/* ---- the interrupts ---- */
/* the reset key, from the window's thread. The interpreter's thread is sent to the reset by the interrupt thread, for 0.3 s only from code of our own or a program's
   (not from the middle of a call of Windows'), then from anywhere, also from where it has the interrupts turned off and never on again. In the middle of a call of Windows' it goes there only when that
   returns. One that waits for ever (a lock nobody gives back) never does: after 0.5 s more it is left where it is, and another thread is the interpreter's */
static uint64_t AskedAt, SentAt;
static int Stuck(void) { return Sent == 1 && OsMicros() - SentAt > 500000; }
void WinResetWhy(void);
void OsResetAsk(void) { OsLog("a reset is asked for"); AskedAt = OsMicros(); MemoryBarrier(); ResetAsked = 1; }
int OsResetWaits(void) { return ResetAsked; }
static void Hold(void) {                        /* the interpreter's thread stopped, where interrupts are on */
    CONTEXT c;
    for(int n = 0;; n++) {
        SuspendThread(MainThread);
        c.ContextFlags = CONTEXT_CONTROL;
        GetThreadContext(MainThread, &c);       /* (it has stopped only when this returns) */
        if((ResetAsked && OsMicros() - AskedAt > 1000000) || Stuck()) return;
        if(!WinPrimask) return;                 /* (WinBasepri holds off PendSV alone, the only priority the firmware masks: PendingRun) */
        ResumeThread(MainThread);
        if(n < 50) for(int k = 0; k < 200; k++) YieldProcessor();
        else if(n < 200) SwitchToThread();
        else Sleep(1);
    }
}
static void SendTo(CONTEXT *c, void *fn);
static DWORD InterruptId, MainId;
static int TestFault;
static void Hang(void) { WinPrimask = 1; for(;;) YieldProcessor(); }        /* (-testfault h: nothing answers any more, but for the reset key) */
static void Waits(void) { WaitForSingleObject(CreateEventW(NULL, TRUE, FALSE, NULL), INFINITE); }          /* (-testfault w: the same, in a call of Windows' that never returns) */
static DWORD WINAPI Another(void *arg) { (void)arg; OsReset(); return 0; }
static DWORD WINAPI Interrupts(void *arg) {
    HANDLE t = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    uint64_t due = OsMicros() + 1000, now;
    (void)arg;
    if(!t) t = CreateWaitableTimerExW(NULL, NULL, 0, TIMER_ALL_ACCESS);
    while(!Stopped) {
        now = OsMicros();
        if(now < due) {
            LARGE_INTEGER w;
            w.QuadPart = -(int64_t)(due - now) * 10;
            SetWaitableTimer(t, &w, 0, NULL, NULL, FALSE);
            WaitForSingleObject(t, 100);
            now = OsMicros();
            if(now < due) continue;
        }
        int ms = 1 + (int)((now - due) / 1000);
        due += (uint64_t)ms * 1000;
        if(ms > 200) ms = 200;                  /* (the PC slept) */
        Hold();
        WinInISR = 15;
        if(!WinPrimask) WinTick(ms);            /* (Hold gives up only for the reset key) */
        if(TestFault && !--TestFault) {         /* -testfault: 3 s after the start, to try what follows one */
            const char *w = OsOptionText("testfault");
            if(*w == 'h') { CONTEXT c; c.ContextFlags = CONTEXT_CONTROL; GetThreadContext(MainThread, &c); SendTo(&c, Hang); SetThreadContext(MainThread, &c); }
            if(*w == 'w') { CONTEXT c; c.ContextFlags = CONTEXT_CONTROL; GetThreadContext(MainThread, &c); SendTo(&c, Waits); SetThreadContext(MainThread, &c); }
            if(*w == 'h' || *w == 'w') { WinInISR = 0; ResumeThread(MainThread); continue; }
            if(*w == 'i') { volatile uintptr_t nowhere = 0x10; *(volatile int *)nowhere = 0; }
            CONTEXT c;
            c.ContextFlags = CONTEXT_CONTROL;
            GetThreadContext(MainThread, &c); c.Rip = 0x20; SetThreadContext(MainThread, &c);
        }
        WinInISR = 0;
        if(ResetAsked && !ResetDue) {
            CONTEXT c;
            c.ContextFlags = CONTEXT_CONTROL;
            GetThreadContext(MainThread, &c);
            if(c.Rip < 0x100000000ull || OsMicros() - AskedAt > 300000) { WinResetWhy(); ResetDue = 1; }
        }
        if(Stuck()) {
            HANDLE t = CreateThread(NULL, 1 << 20, Another, NULL, CREATE_SUSPENDED, &MainId);
            if(t) { OsLog("the interpreter's thread waits for ever: another takes its place"); MainThread = t; WinPrimask = 1; Sent = 2; }      /* (the old one stays stopped) */
            else SentAt = OsMicros();
        } else if(ResetDue && !Sent) {          /* the thread sent to the reset from wherever it is */
            CONTEXT c;
            c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
            GetThreadContext(MainThread, &c);
            SendTo(&c, OsReset);
            WinPrimask = 1; Sent = 1; SentAt = OsMicros();
            SetThreadContext(MainThread, &c);
        }
        ResumeThread(MainThread);
        SetEvent(TickEvent);
    }
    return 0;
}

const uint8_t *OsResource(int id, uint32_t *size) {
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA); HGLOBAL g = r ? LoadResource(NULL, r) : NULL;
    *size = r ? SizeofResource(NULL, r) : 0;
    return g ? LockResource(g) : NULL;
}
void OsGuard(void *p, int on) { DWORD was; VirtualProtect(p, 4096, PAGE_READWRITE | (on ? PAGE_GUARD : 0), &was); }
/* ---- a fault: where, for the log; then MMBasic starts again and says so, as the CMM2 does ---- */
static int Readable(const void *p) {
    MEMORY_BASIC_INFORMATION b;
    return VirtualQuery(p, &b, sizeof(b)) && b.State == MEM_COMMIT && !(b.Protect & (PAGE_NOACCESS | PAGE_GUARD));
}
/* a whole-number division by zero, or one whose answer does not fit: the ARM gives 0 (so the remainder is the number), or
   the lowest number, and goes on, where an Intel processor stops. The answer is put in and the instruction passed over */
static int Divide(CONTEXT *c) {
    uint8_t *p = (uint8_t *)(uintptr_t)c->Rip, op; int rex = 0, w16 = 0, n = 0, bits;
    while(p[n] == 0x66 || p[n] == 0xF2 || p[n] == 0xF3 || p[n] == 0x2E || p[n] == 0x3E) w16 |= p[n++] == 0x66;
    if((p[n] & 0xF0) == 0x40) rex = p[n++];
    op = p[n++];
    if(op != 0xF7 && op != 0xF6) return 0;
    int m = p[n++], mod = m >> 6, reg = m >> 3 & 7, rm = m & 7;
    if(reg < 6) return 0;                       /* 6: div, 7: idiv */
    if(mod != 3) {
        int base = rm;
        if(rm == 4) base = p[n++] & 7;
        if(mod == 1) n++; else if(mod == 2 || (mod == 0 && base == 5)) n += 4;
    }
    bits = op == 0xF6 ? 8 : rex & 8 ? 64 : w16 ? 16 : 32;
    /* which of the two: the divisor is not looked at, but -1 is the only one that overflows a number its own width */
    int over = 0; DWORD64 a = c->Rax, d = c->Rdx;
    if(reg == 7) {
        if(bits == 64) over = a == 0x8000000000000000ull && d == ~0ull;
        else if(bits == 32) over = (uint32_t)a == 0x80000000u && (uint32_t)d == 0xFFFFFFFFu;
        if(over && mod == 3) {                  /* (the register can be looked at, so 0 is told from -1) */
            DWORD64 *r[] = {&c->Rax, &c->Rcx, &c->Rdx, &c->Rbx, &c->Rsp, &c->Rbp, &c->Rsi, &c->Rdi, &c->R8, &c->R9, &c->R10, &c->R11, &c->R12, &c->R13, &c->R14, &c->R15};
            DWORD64 v = *r[rm | (rex & 1) << 3];
            if(bits == 32 ? !(uint32_t)v : !v) over = 0;
        }
    }
    if(bits == 8) c->Rax = (a & ~0xFFFFull) | (a & 0xFF) << 8;
    else if(bits == 16) { c->Rax = a & ~0xFFFFull; c->Rdx = (d & ~0xFFFFull) | (a & 0xFFFF); }
    else if(bits == 32) { c->Rax = over ? (uint32_t)a : 0; c->Rdx = over ? 0 : (uint32_t)a; }
    else { c->Rax = over ? a : 0; c->Rdx = over ? 0 : a; }
    c->Rip += n;
    return 1;
}
static void SendTo(CONTEXT *c, void *fn) {      /* a thread to go on at fn, on the spare stack */
    c->Rip = (DWORD64)(uintptr_t)fn;
    c->Rsp = (DWORD64)(uintptr_t)(Scrap + SCRAP / 2 - 72);
}
static uint32_t CrashAt[3];                     /* where, the caller, the address that was wrong */
static void Crashed(void) { WinCrash(CrashAt[0], CrashAt[1], CrashAt[2]); }
static DWORD WINAPI Interrupts(void *arg);
static void InterruptsAgain(void) { Interrupts(NULL); ExitThread(0); }
/* A program that uses address 0 and a little above: on the CMM2 that is memory (the ITCM RAM), so a pointer that was never set does no harm there, and some of the
   ported programs have one. Windows lets nothing be there. The instruction is given 64 KB of memory of its own instead: the register that holds the address is
   moved there for that one instruction, which the processor then stops after (the trap flag), and put back. */
static struct { DWORD64 *reg, was, now; int string; } Low[2]; static uint8_t *LowRam; static int LowSaid; static CONTEXT *LowContext[2];
void OsLowClear(void) { if(LowRam) memset(LowRam, 0, 0x20000); LowSaid = 0; }
static int LowBase(const uint8_t *p, int *string) {        /* which register: its number, or -1 */
    int n = 0, rex = 0, op, map = 1, m, base;
    *string = 0;
    while(p[n] == 0x66 || p[n] == 0xF2 || p[n] == 0xF3 || p[n] == 0x2E || p[n] == 0x3E || p[n] == 0x26 || p[n] == 0x36 || p[n] == 0xF0) n++;
    if(p[n] == 0xC5) { rex = 0; map = 2; n += 2; }          /* (VEX) */
    else if(p[n] == 0xC4) { rex = !(p[n + 1] & 0x20); map = 2; n += 3; }
    else {
        if((p[n] & 0xF0) == 0x40) rex = p[n++] & 1;
        if(p[n] == 0x0F) { map = 2; n++; if(p[n] == 0x38 || p[n] == 0x3A) n++; }
    }
    op = p[n++];
    if(map == 1) {
        if(op == 0xA4 || op == 0xA5 || op == 0xA6 || op == 0xA7) { *string = 1; return -2; }       /* (two addresses) */
        if(op == 0xAA || op == 0xAB || op == 0xAE || op == 0xAF) { *string = 1; return 7; }
        if(op == 0xAC || op == 0xAD) { *string = 1; return 6; }
        if(op >= 0xA0 && op <= 0xA3) return -1;
    }
    m = p[n++]; base = m & 7;
    if(m >> 6 == 3) return -1;
    if(base == 4) { base = p[n] & 7; if(base == 5 && !(m >> 6)) return -1; }
    else if(base == 5 && !(m >> 6)) return -1;
    return base | rex << 3;
}
static int LowMemory(CONTEXT *c, uint32_t at, int isr) {
    DWORD64 *r[] = {&c->Rax, &c->Rcx, &c->Rdx, &c->Rbx, &c->Rsp, &c->Rbp, &c->Rsi, &c->Rdi, &c->R8, &c->R9, &c->R10, &c->R11, &c->R12, &c->R13, &c->R14, &c->R15};
    int s, b = LowBase((const uint8_t *)(uintptr_t)c->Rip, &s);
    if(b == -2) b = c->Rsi < 0x10000 ? 6 : 7;
    if(b < 0 || b == 4 || (Low[isr].reg && s != Low[isr].string)) return 0;
    if(!LowRam && !(LowRam = VirtualAlloc(NULL, 0x20000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))) return 0;
    if(LowSaid++ < 20) OsLog("the program uses address %X, at %llX", at, c->Rip);
    LowContext[isr] = c; Low[isr].reg = r[b]; Low[isr].was = *r[b]; *r[b] += (DWORD64)(uintptr_t)LowRam; Low[isr].now = *r[b]; Low[isr].string = s;
    c->EFlags |= 0x100;
    return 1;
}
static int LowDone(CONTEXT *c, int isr) {
    if(!Low[isr].reg) return 0;
    DWORD64 *r = (DWORD64 *)((char *)c + ((char *)Low[isr].reg - (char *)LowContext[isr]));
    if(Low[isr].string) *r -= (DWORD64)(uintptr_t)LowRam; else if(*r == Low[isr].now) *r = Low[isr].was;
    Low[isr].reg = NULL; c->EFlags &= ~0x100u;
    return 1;
}
int WinCSubFault(int isr, const unsigned long long *regs, uint32_t at, int write); void WinCSubFaulted(void);
/* Windows tells of every exception first, also of those that a DLL throws and catches itself (those of Windows and of the graphics cards are often written in C++):
   only a fault of the processor's own is one here */
static int IsFault(DWORD code) {
    switch(code) {
        case EXCEPTION_ACCESS_VIOLATION: case EXCEPTION_IN_PAGE_ERROR: case EXCEPTION_ILLEGAL_INSTRUCTION: case EXCEPTION_PRIV_INSTRUCTION: case EXCEPTION_STACK_OVERFLOW:
        case EXCEPTION_GUARD_PAGE: case EXCEPTION_DATATYPE_MISALIGNMENT: case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: case EXCEPTION_INT_DIVIDE_BY_ZERO: case EXCEPTION_INT_OVERFLOW:
        case EXCEPTION_FLT_DENORMAL_OPERAND: case EXCEPTION_FLT_DIVIDE_BY_ZERO: case EXCEPTION_FLT_INEXACT_RESULT: case EXCEPTION_FLT_INVALID_OPERATION:
        case EXCEPTION_FLT_OVERFLOW: case EXCEPTION_FLT_STACK_CHECK: case EXCEPTION_FLT_UNDERFLOW: return 1;
    }
    return 0;
}
static HMODULE ModuleAt(DWORD64 at) {
    HMODULE m = NULL;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(uintptr_t)at, &m);
    return m;
}
static int Where(EXCEPTION_RECORD *r, DWORD64 rip, char *m) {       /* " in NAME.dll+1234": for C++'s, the DLL that threw it */
    WCHAR w[600] = L"", *b; int cpp = r->ExceptionCode == 0xE06D7363u && r->NumberParameters >= 4;
    HMODULE h = cpp ? (HMODULE)(uintptr_t)r->ExceptionInformation[3] : ModuleAt(rip);
    if(!h || !GetModuleFileNameW(h, w, 599)) return 0;
    b = wcsrchr(w, L'\\'); b = b ? b + 1 : w; b[60] = 0;
    return cpp ? sprintf(m, " thrown by %ls", b) : sprintf(m, " in %ls+%llX", b, (unsigned long long)(rip - (uintptr_t)h));
}
static LONG WINAPI NobodyTook(EXCEPTION_POINTERS *e) {              /* one that no DLL caught */
    char m[300]; int n = sprintf(m, "fault %08lX at %08llX", e->ExceptionRecord->ExceptionCode, e->ContextRecord->Rip);
    Where(e->ExceptionRecord, e->ContextRecord->Rip, m + n);
    OsFatal(m);
    return EXCEPTION_EXECUTE_HANDLER;
}
static LONG WINAPI Fault(EXCEPTION_POINTERS *e) {
    static volatile LONG once; char m[1200]; int n, isr = GetCurrentThreadId() == InterruptId;
    DWORD code = e->ExceptionRecord->ExceptionCode;
    if(code == EXCEPTION_SINGLE_STEP && LowDone(e->ContextRecord, isr)) return EXCEPTION_CONTINUE_EXECUTION;
    if(code == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->ExceptionInformation[0] < 2 && e->ExceptionRecord->ExceptionInformation[1] < 0x10000 && e->ContextRecord->Rip >= 0x10000 &&
       WinAppRuns(e->ContextRecord->Rsp, isr) && LowMemory(e->ContextRecord, (uint32_t)e->ExceptionRecord->ExceptionInformation[1], isr)) return EXCEPTION_CONTINUE_EXECUTION;
    if(code == EXCEPTION_GUARD_PAGE && WinAppGuard() && e->ContextRecord->Rsp > WinAppGuard() + 0x20000ull && WinAppRuns(e->ContextRecord->Rsp, isr)) return EXCEPTION_CONTINUE_EXECUTION;       /* (a program that fills its own stack with a pattern: not a full one) */
    if(!IsFault(code) || (!isr && GetCurrentThreadId() != MainId && ModuleAt(e->ContextRecord->Rip) != GetModuleHandleW(NULL) && e->ContextRecord->Rip >= 0x100000000ull)) {
        static volatile LONG told;                                  /* a DLL's own, on a thread that runs no BASIC: it may be caught there, else NobodyTook */
        if(Log && code >= 0xC0000000u && InterlockedIncrement(&told) <= 20) {
            char w[200] = ""; Where(e->ExceptionRecord, e->ContextRecord->Rip, w);
            OsLog("exception %08lX at %08llX%s: left to who raised it", code, e->ContextRecord->Rip, w);
        }
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if((code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_INT_OVERFLOW) && Divide(e->ContextRecord)) return EXCEPTION_CONTINUE_EXECUTION;
    if(code == EXCEPTION_ACCESS_VIOLATION && (isr || GetCurrentThreadId() == MainId) &&             /* a CSUB's wild address: a BASIC error (csub.c), and MMBasic goes on */
       WinCSubFault(isr, &e->ContextRecord->Rax, (uint32_t)e->ExceptionRecord->ExceptionInformation[1], e->ExceptionRecord->ExceptionInformation[0] == 1)) {
        e->ContextRecord->Rsp = ((e->ContextRecord->Rsp - 256) & ~15ull) - 8; e->ContextRecord->Rip = (DWORD64)(uintptr_t)WinCSubFaulted;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if(InterlockedIncrement(&once) > 1) TerminateProcess(GetCurrentProcess(), 4);
    WinPrimask = 1;
    CONTEXT *c = e->ContextRecord;
    n = sprintf(m, "fault %08lX at %08llX", code, c->Rip);
    if(!isr) n += Where(e->ExceptionRecord, c->Rip, m + n);         /* (the interpreter is stopped while the interrupt thread runs, and may have the loader's lock) */
    if(code == EXCEPTION_GUARD_PAGE) n += sprintf(m + n, " (a stack is full)");
    if(code == EXCEPTION_ACCESS_VIOLATION) n += sprintf(m + n, " %s %llX", e->ExceptionRecord->ExceptionInformation[0] ? "writing" : "reading", (unsigned long long)e->ExceptionRecord->ExceptionInformation[1]);
    n += sprintf(m + n, "%s\n rax %llx rbx %llx rcx %llx rdx %llx rsi %llx rdi %llx rsp %llx rbp %llx r8 %llx r9 %llx\n calls:", isr ? " (interrupt)" : "",
        c->Rax, c->Rbx, c->Rcx, c->Rdx, c->Rsi, c->Rdi, c->Rsp, c->Rbp, c->R8, c->R9);
    uint32_t lo = (uint32_t)(uintptr_t)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS *h = (IMAGE_NT_HEADERS *)(uintptr_t)(lo + ((IMAGE_DOS_HEADER *)(uintptr_t)lo)->e_lfanew);
    uint32_t hi = lo + h->OptionalHeader.BaseOfCode + h->OptionalHeader.SizeOfCode;
    uint64_t *sp = (uint64_t *)(uintptr_t)(c->Rsp & ~7ull);
    CrashAt[0] = (uint32_t)c->Rip; CrashAt[1] = 0;
    CrashAt[2] = code == EXCEPTION_ACCESS_VIOLATION ? (uint32_t)e->ExceptionRecord->ExceptionInformation[1] : 0xFFFFFFFFu;
    for(int i = 0, k = 0; i < 1500 && k < 24; i++) {        /* what on the stack looks like a return address */
        if(!Readable(sp + i)) break;
        if(((sp[i] > lo && sp[i] < hi) || (sp[i] > 0x14001000 && sp[i] < 0x20000000 && Readable((void *)(uintptr_t)(sp[i] - 8)))) && (((uint8_t *)(uintptr_t)sp[i])[-5] == 0xE8 || ((uint8_t *)(uintptr_t)sp[i])[-2] == 0xFF || ((uint8_t *)(uintptr_t)sp[i])[-3] == 0xFF)) {
            if(!k) CrashAt[1] = (uint32_t)sp[i];
            n += sprintf(m + n, " %llX", (unsigned long long)sp[i]); k++;
        }
    }
    OsLog("%s", m);
    if(!isr && GetCurrentThreadId() != MainId) {            /* a helper of the layer's own: nothing to start again */
        OsFatal(m);
    }
    once = 0;
    if(isr) {
        CONTEXT v;
        v.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
        GetThreadContext(MainThread, &v);
        SendTo(&v, Crashed);
        WinInISR = 0;
        SetThreadContext(MainThread, &v);
        ResumeThread(MainThread);
        c->Rip = (DWORD64)(uintptr_t)InterruptsAgain;
        c->Rsp = (c->Rsp & ~15ull) - 4096 - 8;
    } else SendTo(c, Crashed);
    return EXCEPTION_CONTINUE_EXECUTION;
}
/* -testfault throw: a C++ exception that is thrown and caught as within a DLL of Windows or of a graphics card, to try what follows one */
static LONG WINAPI Caught(EXCEPTION_POINTERS *e) { return e->ExceptionRecord->ExceptionCode == 0xE06D7363u ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH; }
void OsThrowTest(void) {
    const char *t = OsOptionText("testfault");
    if(!t || strcmp(t, "throw")) return;
    void *h = AddVectoredExceptionHandler(0, Caught); ULONG_PTR a[4] = {0x19930520, 0, 0, (ULONG_PTR)GetModuleHandleW(L"kernel32.dll")};
    RaiseException(0xE06D7363u, 0, 4, a);
    RemoveVectoredExceptionHandler(h);
    OsLog("a thrown exception was caught, and this went on");
}
static DWORD WINAPI Interpreter(void *arg) {
    (void)arg;
    WinRunOn(Boot, (void *)(uintptr_t)(STACK_BASE + STACK_SIZE - 64), (void *)(uintptr_t)STACK_BASE);
    return 0;
}

int OsMain(void) {
    OsDllStart();
    WCHAR **w = CommandLineToArgvW(GetCommandLineW(), &OsArgc);
    OsArgv = calloc(OsArgc + 1, sizeof(char *));
    for(int i = 0; i < OsArgc; i++) {
        int n = WideCharToMultiByte(CP_UTF8, 0, w[i], -1, NULL, 0, NULL, NULL);
        OsArgv[i] = malloc(n);
        WideCharToMultiByte(CP_UTF8, 0, w[i], -1, OsArgv[i], n, NULL, NULL);
    }
    QueryPerformanceFrequency(&QpcFreq); QueryPerformanceCounter(&QpcStart);
    const char *lg = OsOptionText("log");
    if(lg) Log = fopen(*lg ? lg : "mmbasic.log", "a");
    if(OsOptionText("testfault") && strcmp(OsOptionText("testfault"), "throw")) TestFault = 3000;
    MemoryMap();
    CoreSections();
    Scrap = OsAlloc(SCRAP);
    AddVectoredExceptionHandler(1, Fault);
    SetUnhandledExceptionFilter(NobodyTook);
    TickEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    { extern void NetInit(void); NetInit(); }
    WinResetState();
    int win = !OsOptionText("console") || OsOptionText("window");
    OsSoundOpen(); OsSoundKeepOpen();
    if(win) OsWindowOpen();
    OsConsoleStart();
    MainThread = CreateThread(NULL, 1 << 20, Interpreter, NULL, CREATE_SUSPENDED, &MainId);
    HANDLE i = CreateThread(NULL, 1 << 20, Interrupts, NULL, 0, &InterruptId);
    SetThreadPriority(i, THREAD_PRIORITY_TIME_CRITICAL);
    ResumeThread(MainThread);
    if(win) OsWindowRun(); else WaitForSingleObject(MainThread, INFINITE);
    return 0;
}
int main(void) { return OsMain(); }
