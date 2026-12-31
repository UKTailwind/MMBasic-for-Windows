/* setjmp and longjmp for the CMM2's source: registers only, with no unwinding, as a jump may leave a thread's stack.
   The stack pointer's low word is word 8, where LoaderError looks for it. */
#ifndef WIN_SETJMP_H
#define WIN_SETJMP_H
typedef struct { unsigned long long r[10], x[20], teb[3]; } WinJmp;
typedef WinJmp jmp_buf[1];
#ifdef __cplusplus
extern "C" {
#endif
int WinSetjmp(WinJmp *b) __attribute__((returns_twice));
void WinLongjmp(WinJmp *b, int v) __attribute__((noreturn));
#ifdef __cplusplus
}
#endif
#define setjmp(b) WinSetjmp(b)
#define longjmp(b, v) WinLongjmp(b, v)
#endif
