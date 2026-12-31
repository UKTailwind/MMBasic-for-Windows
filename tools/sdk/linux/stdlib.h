#pragma GCC system_header
#include_next <stdlib.h>
#ifndef CMM2L_STDLIB_H
#define CMM2L_STDLIB_H
#undef environ
#ifdef __cplusplus
extern "C" {
#endif
extern char **environ;
void *memalign(size_t a, size_t n); void *reallocf(void *p, size_t n);
#ifdef __cplusplus
}
#endif
#endif
