#pragma GCC system_header
#include_next <string.h>
#ifndef CMM2L_STRING_H
#define CMM2L_STRING_H
#include <strings.h>
#ifndef __cplusplus
/* (C++ has them already) */
char *strcasestr(const char *a, const char *b); void *memmem(const void *h, size_t hn, const void *n, size_t nn); void *mempcpy(void *d, const void *s, size_t n);
void *memrchr(const void *s, int c, size_t n); char *strchrnul(const char *s, int c); size_t strlcpy(char *d, const char *s, size_t n); size_t strlcat(char *d, const char *s, size_t n);
#endif
#endif
