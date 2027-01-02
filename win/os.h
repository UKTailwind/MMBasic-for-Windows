/* The Windows side (os*.c, which include windows.h) as the rest of the layer sees it: no Windows type, no CMM2 type. */
#ifndef WIN_OS_H
#define WIN_OS_H
#include <stdint.h>
#include <stdio.h>
/* os.c: memory, time, interrupts, the reset */
void OsDllStart(void);                          /* Windows' DLLs from its system folder only: win/os_dll.c */
uint64_t OsMicros(void);                        /* since the program started */
int64_t OsTimeUTC(void);                        /* microseconds since 1970 */
int OsZoneOffset(int64_t utc_seconds);          /* the PC's: seconds to add for local time */
int OsKeyboardLanguage(void);                   /* Windows' number for it: 0x0409 US, 0x0809 UK */
void OsSleepMs(int ms);
uint32_t OsMachine(int k);                       /* three numbers that are this PC's */
void OsTickWait(void);
void OsYield(void);
void OsRandom(void *p, int n);
void OsLowClear(void);                          /* the memory that a program finds at address 0 */
void OsThrowTest(void);
void OsFatal(const char *msg);                  /* a message, and the end of the program */
void OsLog(const char *fmt, ...);               /* to the debug log, with -log */
void *OsAlloc(uint32_t size);                   /* pages below 4 GB, zeroed */
const uint8_t *OsResource(int id, uint32_t *size);     /* a file that is in the exe */
void OsGuard(void *page, int on);               /* a page that a full stack meets */
void OsFree(void *p);
void *OsLibLoad(const char *path, const char *name, const void **at, uint32_t *base, uint32_t *size);     /* a DLL: its export name's address */
void OsLibFree(void *lib);
void WinCrash(uint32_t pc, uint32_t lr, uint32_t addr);     /* hal.c: a fault, on a stack of its own: CrashRestart */
void OsReset(void);                             /* a restart: NVIC_SystemReset */
void OsExit(int code);
extern int OsArgc;
extern char **OsArgv;                           /* UTF-8 */
const char *OsOptionText(const char *name);     /* -name value, or NULL */
/* what the layer gives os.c */
int WinAppRuns(uint64_t sp, int isr); uint32_t WinAppGuard(void);
void WinTick(int ms);                           /* in the interrupt thread, the interpreter stopped: ms have passed */
void WinMain2(void);                            /* the firmware's main(), on its own stack */
void WinResetState(void);                       /* the layer's own state, as a reset leaves it */
void WinRegisters(void);                        /* the chip's registers as a reset leaves them */
/* os_con.c: the console on the network port and the terminal */
void OsConsoleStart(void);
int OsConsoleGet(void);                         /* a byte, or -1 */
int OsConsoleBusy(void);                        /* something printed has not gone out yet */
void OsConsolePut(int c);
/* os_win.cpp: the window */
enum { OSK_L8, OSK_565, OSK_4444X2, OSK_8888 };                 /* the pixels: by the table; 16-bit; two ARGB4444 layers, one after the other; 32-bit */
typedef struct { uint8_t *raw; uint32_t bytes; int w, h, kind; uint32_t back, clut[256]; } OsFrame;
int OsFrameBegin(OsFrame *f, uint32_t bytes);
void OsFrameEnd(const OsFrame *f);
enum { OSI_KEYS, OSI_MOUSE, OSI_BREAK, OSI_PASTE };
typedef struct { int kind; uint8_t mods, keys[6], locks; float x, y; int wheel, buttons, bx, by, sets; } OsInput;   /* locks: num 1, caps 2, scroll 4 */
int OsInputGet(OsInput *e);
enum { PASTE_KEYS, PASTE_LINE, PASTE_FILE, PASTE_TEXT, PASTE_ONE };   /* who takes the keys: a program itself; a line typed (the prompt, INPUT); AUTOSAVE; the editor's text; its one-line questions */
int OsPasteGet(int *kind);
int OsPasting(void);
void OsPasteStop(void);
int OsKeyLetter(int usage, int mods, int locks, int press, uint16_t two[2]);
uint32_t OsClipSeq(void);
uint32_t OsClipPut(const char *t, int n);
const char *OsClipGet(int *n);
void OsSoundOpen(void);
void OsSoundKeepOpen(void);
int OsSoundQueued(void);
void OsSoundPut(const uint32_t *frames, int n);
void OsSoundKeep(const uint32_t *frames, int n);
int WinTimerOn(void *timer, int *it);
void OsWindowOpen(void);
void OsWindowRun(void);
int OsWindowThere(void);
void OsWindowPicture(int w, int h);             /* the picture's size in square pixels */
void OsWindowFull(int on);
int OsWindowIsFull(void);
void OsWindowPointer(int show);
void OsPointerTo(int x, int y, int w, int h);   /* the mouse's pointer to a pixel of a picture w by h */
void OsPointerBy(int x, int y, int w, int h);   /* or so many of its pixels from where it is */
int OsWindowActive(void); const char *OsMouseHint(void); void OsResetAsk(void); int OsResetWaits(void); void WinMouseIs(int *x, int *y, int *w, int *h);
/* os_pad.cpp: the game controllers */
enum { OSP_ATTACH, OSP_DETACH, OSP_REPORT };
typedef struct { uint8_t kind, id, xbox, len; uint16_t vid, pid; uint8_t data[64]; } OsPad;
void OsPadStart(void *window);
void OsPadChange(uint64_t device, int there);
void OsPadInput(uint64_t input);
int OsPadGet(OsPad *e);
int OsPadSend(int id, int report, const void *data, int len);
void OsPadRumble(int id, int left, int right);
/* os_com.c: the serial ports, COM1 to COM255 */
#define OSCOMS 255
enum { OSCOM_OK, OSCOM_NONE, OSCOM_BUSY, OSCOM_REFUSED, OSCOM_DENIED };          /* (DENIED: Linux, whose user is not in the group for it) */
extern volatile int OsComNews;
int OsComThere(int n);
int OsComOpen(int n, int baud, int bits, int parity, int stop);
void OsComClose(int n);
int OsComOpened(int n);
int OsComAlive(int n);
int OsComRead(int n, void *buf, int max);
int OsComWrite(int n, const void *buf, int len);
int OsComWaiting(int n);
void OsComBreak(int n, int on);
void OsWindowTitle(const char *utf8);
extern volatile int OsKeepAwake;
void OsTitleTick(void);                         /* input.c: each second, from the window's thread */
const char *WinSettingText(const char *name); void WinSettingTextPut(const char *name, const char *v);     /* winlim.c */
const char *OsCloseQuestion(void);              /* input.c: what to ask before the window closes, or NULL */
/* os_file.c: files. Paths are UTF-8, with / or \ */
#define OSF_READ 1
#define OSF_WRITE 2
#define OSF_NEW 4                               /* fails if it is there */
#define OSF_CREATE 8                            /* made if it is not there */
#define OSF_TRUNC 16
typedef struct { char name[768]; uint64_t size; int dir, readonly, hidden, system, archive; int y, mo, d, h, mi, s; } OsStat;
int64_t OsFileOpen(const char *path, int mode, int *err);       /* a handle, or -1; *err: OSE_ */
void OsFileClose(int64_t h);
int64_t OsFileRead(int64_t h, int64_t at, void *buf, uint32_t n);           /* -1: error */
int64_t OsFileWrite(int64_t h, int64_t at, const void *buf, uint32_t n);
int64_t OsFileSeek(int64_t h, int64_t pos);
int64_t OsFileSize(int64_t h);
int OsFileTruncate(int64_t h);
int OsFileFlush(int64_t h);
int OsFileStat(const char *path, OsStat *st);                   /* 0 or OSE_ */
void *OsDirOpen(const char *path, int *err);
int OsDirNext(void *d, OsStat *st);                             /* 1, or 0 at the end */
void OsDirClose(void *d);
int OsMkdir(const char *path);
int OsRemove(const char *path);
int OsRename(const char *from, const char *to);
int OsChmod(const char *path, int attr, int mask);              /* FatFs's bits */
int OsUtime(const char *path, int y, int mo, int d, int h, int mi, int s);
int OsSame(const char *a, const char *b);                        /* the same file or folder, by whatever names */
int OsDriveThere(int letter);
int OsDiskFree(const char *path, uint64_t *free, uint64_t *total);
/* OPTION MEMORY LARGE's: kept free from the start */
#define OS_LARGE 0x80000000u
#define OS_LARGE_PROG 0xC0000000u
#define OS_LARGE_MAP 0xC2000000u
#define OS_LARGE_END 0xC2200000u
int OsLargeMemory(uint32_t a, uint32_t na, uint32_t b, uint32_t nb, uint32_t c, uint32_t nc);
FILE *OsSettings(int write);
/* os_run.c */
typedef struct OsRun OsRun;
OsRun *OsRunStart(const char *cmd, const char *folder, int capture);
int OsRunRead(OsRun *q, char *b, int n);
int OsRunEnd(OsRun *q, int stop);
int OsComName(int k, char *port, char *name);
int OsEnv(const char *name, char *b, int n);
int64_t OsCounter(void); int64_t OsCounterRate(void);      /* and how much it counts in a second */
extern int OsArgc; extern char **OsArgv;
/* os_pins.c: a Raspberry Pi's connector, its lines by their GPIO numbers (win/pins.c); there is none elsewhere */
enum { OSPIN_FREE, OSPIN_IN, OSPIN_OUT, OSPIN_DRAIN };          /* (DRAIN: open drain) */
enum { OSPIN_FLOAT, OSPIN_UP, OSPIN_DOWN };
enum { OSPIN_RISE = 1, OSPIN_FALL = 2, OSPIN_QUIET = 4 };       /* (QUIET: counted, for OsPinLevel, but no interrupt) */
typedef struct { uint8_t gpio, rise; int n; uint64_t at; } OsEdge;              /* so many changes; when, by OsMicros() */
extern volatile int OsPinNews;                  /* there are some */
int OsPins(void);                               /* 0, or which Raspberry Pi: 3, 4, 5 */
const char *OsPinSet(int gpio, int mode, int pull, int level, int edges);       /* NULL, or why not */
void OsPinPut(int gpio, int level);
int OsPinGet(int gpio);
int OsPinLevel(int gpio, uint32_t *changes);    /* as last seen to change */
int OsPinEdge(OsEdge *e);
void OsExact(int on);                          /* a part whose times are in microseconds: 1 it comes, 2 it begins, 0 it is over */
const char *OsPwmCan(int gpio, uint64_t period);                /* in nanoseconds */
void OsPwm(int gpio, uint64_t period, uint64_t high);
const char *OsPulses(int gpio, const uint8_t *p, int n, int a, int b, int c);
int OsI2cOpen(int bus, const char **why);       /* 1; 0, and why: NULL if it is only not switched on */
void OsI2cClose(int bus);
int OsI2cXfer(int bus, int addr, const uint8_t *w, int wn, uint8_t *r, int rn, uint32_t timeout);
int OsSpiOpen(int bus, int mode, const char **why);
void OsSpiClose(int bus);
int OsSpiXfer(int bus, uint32_t hz, const uint8_t *t, uint8_t *r, int n, const char **why);
int OsTemperature(double *t);                   /* this computer's, in degrees: 0, not known */
const char *OsStartFile(const char **args);
const char *OsHomeDir(void);                                    /* Documents\MMBasic, made if need be */
#ifdef __linux__
const char *OsDriveRoot(int letter);            /* os_file.c: the folder a drive's letter stands for */
int OsRealName(const char *path, char *out);      /* a file by its own name, however its capitals were given: -1, no such folder */
int OsDriveOf(const char *path, const char **rest);
int WinToUtf8(const char *s, char *d, int n);   /* win/fat.c: MMBasic's letters (code page 437) to Linux's, and back; 0: some have none */
int WinFromUtf8(const char *s, char *d, int n);
int WinFromUtf8N(const char *s, int len, char *d);          /* (any bytes, their number) */
#endif
enum { OSE_OK, OSE_NOFILE, OSE_NOPATH, OSE_EXISTS, OSE_DENIED, OSE_NAME, OSE_FULL, OSE_OTHER, OSE_NOTREADY };
#endif
