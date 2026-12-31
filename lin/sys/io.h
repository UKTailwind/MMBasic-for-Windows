/* In place of Windows' io.h (win/pre.h includes it first), for each of the shared files: what Linux's C library has otherwise, or not at all. */
#ifndef LIN_IO_H
#define LIN_IO_H
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include <strings.h>
#include <time.h>
/* a long has 32 bits in these files, as on the CMM2 and on Windows (build_linux.py makes it an int); so these stop at its ends */
#undef LONG_MAX
#undef LONG_MIN
#undef ULONG_MAX
#define LONG_MAX 2147483647
#define LONG_MIN (-2147483647 - 1)
#define ULONG_MAX 4294967295U
static inline int Lin_strtol(const char *s, char **e, int b) { long long v = strtoll(s, e, b); return v > LONG_MAX ? LONG_MAX : v < LONG_MIN ? LONG_MIN : (int)v; }
static inline unsigned Lin_strtoul(const char *s, char **e, int b) { unsigned long long v = strtoull(s, e, b); return v > ULONG_MAX && v < -(unsigned long long)ULONG_MAX ? ULONG_MAX : (unsigned)v; }
#define strtol Lin_strtol
#define strtoul Lin_strtoul
#define atol(s) Lin_strtol(s, NULL, 10)
#endif
