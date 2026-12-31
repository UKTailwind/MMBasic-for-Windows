#pragma GCC system_header
#include_next <stdint.h>
#ifndef CMM2L_STDINT_H
#define CMM2L_STDINT_H
/* (a long is an int in a program: build.py) */
#undef __INT64_C
#undef __UINT64_C
#undef INT64_C
#undef UINT64_C
#undef INTMAX_C
#undef UINTMAX_C
#define __INT64_C(c) c ## LL
#define __UINT64_C(c) c ## ULL
#define INT64_C(c) c ## LL
#define UINT64_C(c) c ## ULL
#define INTMAX_C(c) c ## LL
#define UINTMAX_C(c) c ## ULL
#endif
