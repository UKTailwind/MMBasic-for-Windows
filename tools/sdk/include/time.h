/* (made by sdk/mkinclude.py) */
#pragma GCC system_header
#ifndef CMM2W_IN
#define CMM2W_IN
#define CMM2W_OUT_time_h
#include <win_on.h>
#elif defined(CMM2W_OUT_time_h)
#define CMM2W_OUT_time_h_AGAIN
#endif
#define WIN_PTHREADS_TIME_H
#include <sys/types.h>
#include_next <time.h>
#ifdef CMM2W_OUT_time_h_AGAIN
#undef CMM2W_OUT_time_h_AGAIN
#elif defined(CMM2W_OUT_time_h)
#undef CMM2W_OUT_time_h
#undef CMM2W_IN
#include <win_off.h>
#endif
#ifndef CMM2W_IN
#ifndef CMM2W_OUT_time_h_X
#define CMM2W_OUT_time_h_X
#ifdef __cplusplus
extern "C" {
#endif
typedef int clockid_t;
struct timespec;
int clock_gettime(clockid_t c, struct timespec *t); int clock_getres(clockid_t c, struct timespec *t); int nanosleep(const struct timespec *a, struct timespec *b);
#ifndef CLOCK_REALTIME
#define CLOCK_REALTIME 0
#endif
#undef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 4
#undef CLOCK_PROCESS_CPUTIME_ID
#define CLOCK_PROCESS_CPUTIME_ID 2
#undef CLOCK_THREAD_CPUTIME_ID
#define CLOCK_THREAD_CPUTIME_ID 3
#undef CLOCKS_PER_SEC
#define CLOCKS_PER_SEC 1000000
#undef gmtime_r
#undef localtime_r
#undef asctime_r
#undef ctime_r
struct tm *gmtime_r(const time_t *t, struct tm *o); struct tm *localtime_r(const time_t *t, struct tm *o); char *asctime_r(const struct tm *t, char *o); char *ctime_r(const time_t *t, char *o);
time_t timegm(struct tm *t); char *strptime(const char *s, const char *f, struct tm *t); int stime(const time_t *t);
#ifdef __cplusplus
}
#endif
#endif
#endif
