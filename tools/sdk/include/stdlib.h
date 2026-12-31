/* (made by sdk/mkinclude.py) */
#pragma GCC system_header
#ifndef CMM2W_IN
#define CMM2W_IN
#define CMM2W_OUT_stdlib_h
#include <win_on.h>
#elif defined(CMM2W_OUT_stdlib_h)
#define CMM2W_OUT_stdlib_h_AGAIN
#endif
#include_next <stdlib.h>
#ifdef CMM2W_OUT_stdlib_h_AGAIN
#undef CMM2W_OUT_stdlib_h_AGAIN
#elif defined(CMM2W_OUT_stdlib_h)
#undef CMM2W_OUT_stdlib_h
#undef CMM2W_IN
#include <win_off.h>
#endif
#ifndef CMM2W_IN
#ifndef CMM2W_OUT_stdlib_h_X
#define CMM2W_OUT_stdlib_h_X
#ifdef __cplusplus
extern "C" {
#endif
#undef environ
#undef rand_r
#undef _environ
extern char **environ;
#undef RAND_MAX
#define RAND_MAX 0x7fffffff                     /* (newlib's: Windows' is 0x7fff) */
int mkstemp(char *t); char *mktemp(char *t); char *realpath(const char *p, char *out);
long random(void); void srandom(unsigned s); int rand_r(unsigned *s);
int setenv(const char *n, const char *v, int over); int unsetenv(const char *n);
int posix_memalign(void **p, size_t a, size_t n); void *aligned_alloc(size_t a, size_t n); void *memalign(size_t a, size_t n);
void *reallocarray(void *p, size_t a, size_t b); void *reallocf(void *p, size_t n); double drand48(void); void srand48(long s);
#ifdef __cplusplus
}
#endif
#endif
#endif
