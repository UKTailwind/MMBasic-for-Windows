/* Included before everything in the CMM2's files (gcc's -include): what the ARM build's own headers and compiler gave. */
#ifndef WIN_PRE_H
#define WIN_PRE_H
#define MMB4W 1
#define setmode io_setmode                       /* (the C library's; MMBasic has one of its own) */
#include <io.h>
#undef setmode
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#ifdef __x86_64__
#include <x86intrin.h>                          /* (before ST's headers, whose __I and __O it uses as names) */
#endif
#include <setjmp.h>                             /* (sys/setjmp.h: the layer's own) */
typedef unsigned int uint;
#ifndef M_TWOPI
#define M_TWOPI (3.14159265358979323846 * 2.0)
#endif
int strcasecmp(const char *a, const char *b);
int strncasecmp(const char *a, const char *b, size_t n);
char *strupr(char *s);
char *strcasestr(const char *a, const char *b);
size_t strlcpy(char *d, const char *s, size_t n);
char *strndup(const char *s, size_t n);
#include "cpu.h"
#include "winlim.h"

/* the stack (win/cpu.S, win/hal.c) */
#define WinSP() __get_MSP()
#ifdef __linux__                                /* the lowest address of the stack in use: lin/cpu_*.S keep it; Windows has it in the thread's block */
extern uint64_t WinStackLimit;
#define WinStackLow() WinStackLimit
#else
#define WinStackLow() __readgsqword(0x10)
#endif
#ifdef __aarch64__
#define WinPause() __asm volatile("yield")
#else
#define WinPause() _mm_pause()
#endif
#define WIN_STACK_BASE 0x21000000               /* the interpreter's own: 4 MB, "_ebss" to "_estack" */
#define WIN_STACK_SIZE 0x400000
#define WinOnMainStack(sp) ((uint32_t)(sp) - WIN_STACK_BASE < WIN_STACK_SIZE)
int WinStackSize(int asked);                    /* a thread's: larger than THREAD START's figure */
char *WinStackAlloc(int size);
void WinStackFree(char *stack);
uint32_t *WinStackMake(char *stack, int size, void (*fn)(void));
void WinCall2On(void (*fn)(int, int), int a, int b, void *stacktop);
void *WinFloodStack(void);

/* the clocks: the timers' counters are read through these */
uint32_t WinTimerGet(void *timer);                /* the timer's registers: TIM16, ... */
void WinTimerSet(void *timer, uint32_t v);
uint32_t WinCycles(void);                       /* DWT->CYCCNT: 480 to the microsecond */
int WinIsConst(const void *p);                  /* in the program's code or constants, not in memory that can be written */
uint32_t WinScanline(void);
void WinClut(int n, uint32_t rgb);
void WinPins(void *port, uint32_t bsrr);
void WinPinsNot(void *port, uint32_t bits);     /* pins.c */
uint32_t WinPinsIn(void *port, uint32_t bits);
void WinPinPull(void *port, uint32_t bit, int pull);
int WinPinsThere(void); void WinPinsGo(void); void WinExact(int on); int WinDht(int pin, long long *bits); void WinWire(int pin); void WinWireFree(int pin); void WinWireAt(int us);
#define WIN_PIN_WORDS(X) X(cmd_pin) X(fun_pin) X(cmd_setpin) X(cmd_pulse) X(cmd_port) X(fun_port) X(cmd_ir) X(cmd_bitbang) X(cmd_humid) X(cmd_ws2812) X(cmd_bitstream) X(cmd_i2c) X(cmd_i2c_2) X(cmd_onewire) X(cmd_pwm) X(cmd_spi) X(fun_spi) X(cmd_spi_2) X(fun_spi2) X(fun_distance) X(fun_pulsin) X(fun_nunchuck) X(fun_classic) X(fun_ds18b20) X(cmd_ds18b20)
#define X(f) void Pin_##f(void);
WIN_PIN_WORDS(X)                                /* (the commands and functions themselves where there are pins, and WinNoHardware where not) */
#undef X
struct s_PinDef; struct s_PinDef *WinPinDef(const struct s_PinDef *def);
int64_t WinPinNow(int pin);
const char *WinComNone(int n);                  /* com.c */
int WinI2c(void *h, int *held, uint16_t addr8, uint8_t *buf, int n, int rd, int hold, uint32_t timeout);
void WinI2cRelease(void *h, int *held);
extern int WinSpiHz;
void WinSpiMany(void *h, uint32_t *d, uint32_t n, int rd);
int WinWs2812(int pin, const uint8_t *p, int n, int t1h, int t1l, int t0h);
void WinIrPulses(int pin, int halves);
int WinKeyChar(int key, int mods);              /* input.c: the letter, from Windows' keyboard layout; -1: the firmware's own */
unsigned char WinKeyPress(int key, int mods);
int WinDriveThere(int letter);                  /* A: (and B:) always; the others as Windows has them */
int WinSame(const char *a, const char *b);      /* fat.c: one file or folder by two names */
int WinInside(const char *dir, const char *p);
void WinRelax(void);                            /* in a wait for an interrupt: gives the PC's time back */
void WinMouseTo(int c, int x, int y);          /* a program moves the mouse */
extern int WinAppMouse;                         /* the loaded program looks at the mouse: Windows' arrow is not wanted over it */
void WinPadRumble(int address, int left, int right);
void WinFirstStart(void);                       /* options as a first start sets them: the keyboard */
/* csub.c: a CSUB's machine code */
long long WinCSub(char *cmd, unsigned int *code, unsigned int start, void *const *args); void WinCSubInt(unsigned int to);
void WinCSubNew(void); void WinCSubCheck(void); void WinErrorFirst(char *msg); uint32_t WinCallTable(int soft);
#define CSUB_OLD_SLOTS 58                       /* CallTable's entries */
/* wincmd.c: this version's own words */
int WinCommand(char *p);
int WinNameIs(const char *p, const char *end);
int WinFunction(int k, char *bracket, double *f, long long *i64, char **s, int *t);
int WinGamepadCmd(char *p); int WinGuiCmd(char *p); int WinListCmd(char *p); int WinPlayCmd(char *p); int WinMath(char *p);
int WinInfo(char *p); int WinTurtleCmd(char *p, void *state);
void WinAtPrompt(void); void WinPasteEnd(void); int WinClipIn(uint32_t *seq, const char **t); uint32_t OsClipSeq(void), OsClipPut(const char *, int); extern volatile int WinPasteTo; char *WinChdir(char *p);
int WinModeSize(int *mode, int *w, int *h, int *font); int WinModeAsked(char *p, char *depth, int max); int WinModeNow(void); void WinModeDefault(void);
void WinNoHardware(void);                       /* "Not available on Windows" */
#endif
