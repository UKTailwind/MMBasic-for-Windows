#ifndef CMM2W_SETJMP_H
#define CMM2W_SETJMP_H
#ifdef __cplusplus
extern "C" {
#endif
typedef unsigned long long jmp_buf[30] __attribute__((aligned(16)));
typedef jmp_buf sigjmp_buf;
int setjmp(jmp_buf b) __attribute__((returns_twice)); int _setjmp(jmp_buf b) __attribute__((returns_twice));
void longjmp(jmp_buf b, int v) __attribute__((noreturn)); void _longjmp(jmp_buf b, int v) __attribute__((noreturn));
#define setjmp(b) setjmp(b)
#define sigsetjmp(b, s) setjmp(b)
#define siglongjmp(b, v) longjmp(b, v)
#ifdef __cplusplus
}
#endif
#endif
