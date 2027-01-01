/* A program that waits asks the same few services again and again: is there a key, what is the time, where is the mouse. A CMM2 has nothing else to do meanwhile; here that
   takes a whole processor (a user of WordGrinder said so, December 2026), and warms a Raspberry Pi. So when these have been asked one straight after another for two
   milliseconds, with nothing new in the answers and less than half a microsecond (WAITGAP) of the program's own work between them, it rests till the next millisecond, again and again
   until it does something else. What has an effect (a character, a file, a drawing) starts the wait again, and so does a look at
   a register, which may be for where the display's beam is; a short wait for a moment in time is never made longer. Included by core/Src/Loader.c, whose table of services has these. */
#include "os.h"
#include "hw.h"
#if defined(__aarch64__)
#define WAITGAP 500000                          /* (a Raspberry Pi, and it goes at a third of its speed while there is little to do: two microseconds) */
#else
#define WAITGAP 2000000
#endif
static int64_t WaitOut, WaitGap, WaitUs, WaitFrom, WaitPass; static int WaitN;      /* the last answer's time, the gap allowed, a microsecond, when this wait began, the last tick's gap; the questions */
static int WaitBroken(void) {
    int64_t n = OsCounter(), g = n - WaitOut;
    if(g <= WaitGap) return 0;
    if(g > WaitUs * 50 || n - WaitPass < WaitUs * 300) return 1;
    WaitPass = n; return 0;                     /* (the millisecond's tick takes a few microseconds itself: one such gap now and then is no work) */
}
static int WaitLong(void) { return OsCounter() - WaitFrom > WaitUs * 2000; }
static void WaitAsk(void) { if(!WinInISR && (WinHwUsed || WaitBroken())) WaitN = WinHwUsed = 0; }
static void WaitAnswer(int nothing) {
    if(WinInISR) return;
    if(!nothing) WaitN = 0;
    else if(!WaitN++) { WaitUs = OsCounterRate() / 1000000; WaitGap = OsCounterRate() / WAITGAP; WaitFrom = OsCounter(); }
    else if(WaitN >= 64 && WaitLong()) { WaitN = 48; WinRelax(); }
    WaitOut = OsCounter();
}
static void w_delay(uint32_t us) {              /* (many wait with a short delay between two looks: in a long wait that is a rest too) */
    WaitAsk();
    if(!WinInISR && WaitN && us >= 100 && WaitLong()) for(uint64_t end = MicrosNow() + us; MicrosNow() < end; ) WinRelax();
    else ld_delay(us);
    WaitAnswer(1);
}
#define WAITS(T, name, with, call, nothing) static T w_##name with { WaitAsk(); T r = call; WaitAnswer(nothing); return r; }
#define WORKS(T, name, with, call) static T w_##name with { WaitN = 0; return call; }
#define WORKSV(name, with, call) static void w_##name with { WaitN = 0; call; }
WAITS(int, getc, (void), ld_getc(), r < 0)
WAITS(int, poll, (void), ld_poll(), !r)
WAITS(uint64_t, micros, (void), MicrosNow(), 1)
WAITS(int, breaktake, (void), ld_breaktake(), !r)
WAITS(int, keys, (int k[7]), ld_keys(k), 1)
WAITS(int, keysraw, (uint8_t k[8]), ld_keysraw(k), 1)
WAITS(int, mouse, (int m[4]), ld_mouse(m), 1)
WAITS(int, touch, (int t[3]), ld_touch(t), 1)
WAITS(int, gamepad, (int n, int *x, int *y), USBGamepadState(n, x, y), 1)
WAITS(int, gamepadaxes, (int n, int v[6]), USBGamepadAxes(n, v), 1)
WAITS(int, comread, (int com, uint8_t *b, uint32_t n), ld_comread(com, b, n), r <= 0)
WAITS(int, comavail, (int com), ld_comavail(com), r <= 0)
WAITS(int, comconnected, (int com), ld_comconnected(com), 1)
WAITS(int, netpoll, (void), LoaderNetPoll(), 1)
WAITS(int, sockrecv, (int h, uint8_t *b, int n, uint8_t *ip, int *port), LoaderSockRecv(h, b, n, ip, port), r <= 0)
WAITS(int, sockstate, (int h), LoaderSockState(h), 1)
WAITS(int, musicplaying, (void), OPLStreamPlaying(), 1)
WAITS(int, soundstate, (void), ld_soundstate(), 1)
WAITS(long long, clockutc, (void), ld_clockutc(), 1)
WORKSV(putc, (int c), ld_putc(c))
WORKSV(puts, (const char *s), ld_puts(s))
WORKS(int32_t, read, (int h, void *b, uint32_t n), ld_read(h, b, n))
WORKS(int32_t, write, (int h, const void *b, uint32_t n), ld_write(h, b, n))
WORKS(int, seek, (int h, uint32_t p), ld_seek(h, p))
WORKSV(oplwrite, (void *c, uint32_t r, uint32_t v), ld_oplwrite(c, r, v))
WORKS(int, comwrite, (int com, const uint8_t *b, uint32_t n), ld_comwrite(com, b, n))
WORKS(int, gpixel, (int x, int y, int c), ld_gpixel(x, y, c))
WORKS(int, exec, (char *t), ld_exec(t))
WORKS(int, socksend, (int h, const uint8_t *b, int n, const uint8_t *ip, int port), LoaderSockSend(h, b, n, ip, port))
WORKSV(pinwrite, (int gp, int v), ld_pinwrite(gp, v))
#undef WAITS
#undef WORKS
#undef WORKSV
