/* (made by sdk/mkinclude.py) */
#pragma GCC system_header
#ifndef CMM2W_IN
#define CMM2W_IN
#define CMM2W_OUT_string_h
#include <win_on.h>
#elif defined(CMM2W_OUT_string_h)
#define CMM2W_OUT_string_h_AGAIN
#endif
#include_next <string.h>
#ifdef CMM2W_OUT_string_h_AGAIN
#undef CMM2W_OUT_string_h_AGAIN
#elif defined(CMM2W_OUT_string_h)
#undef CMM2W_OUT_string_h
#undef CMM2W_IN
#include <win_off.h>
#endif
#ifndef CMM2W_IN
#ifndef CMM2W_OUT_string_h_X
#define CMM2W_OUT_string_h_X
#ifdef __cplusplus
extern "C" {
#endif
char *strcasestr(const char *a, const char *b); size_t strlcpy(char *d, const char *s, size_t n); size_t strlcat(char *d, const char *s, size_t n);
char *strsep(char **s, const char *d); char *strndup(const char *s, size_t n); void *memmem(const void *h, size_t hn, const void *n, size_t nn);
void *mempcpy(void *d, const void *s, size_t n); char *stpcpy(char *d, const char *s); char *stpncpy(char *d, const char *s, size_t n); void *memrchr(const void *s, int c, size_t n);
char *strchrnul(const char *s, int c); char *strtok_r(char *s, const char *d, char **p); int strcasecmp(const char *a, const char *b);
int strncasecmp(const char *a, const char *b, size_t n); int strerror_r(int e, char *b, size_t n); size_t strnlen(const char *s, size_t n);
void bzero(void *d, size_t n); void bcopy(const void *s, void *d, size_t n); void explicit_bzero(void *d, size_t n); int bcmp(const void *a, const void *b, size_t n); char *index(const char *s, int c); char *rindex(const char *s, int c);
int ffs(int v);
#ifdef __cplusplus
}
#endif
#endif
#endif
