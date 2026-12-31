#pragma GCC system_header
#include <sys/types.h>
#include_next <time.h>
#include <bits/types/struct_timeval.h>
#ifndef CMM2L_TIME_H
#define CMM2L_TIME_H
#undef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 4
#undef CLOCK_PROCESS_CPUTIME_ID
#define CLOCK_PROCESS_CPUTIME_ID 2
#undef CLOCK_THREAD_CPUTIME_ID
#define CLOCK_THREAD_CPUTIME_ID 3
#ifdef __cplusplus
extern "C" int stime(const time_t *t);
#else
char *strptime(const char *s, const char *f, struct tm *t); int stime(const time_t *t);
#endif
#endif
