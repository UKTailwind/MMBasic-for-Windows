#ifndef CMM2W_SYSTIME_H
#define CMM2W_SYSTIME_H
#include <time.h>
#ifndef timercmp
#define timercmp(a, b, C) (((a)->tv_sec == (b)->tv_sec) ? ((a)->tv_usec C (b)->tv_usec) : ((a)->tv_sec C (b)->tv_sec))
#define timerclear(a) ((a)->tv_sec = (a)->tv_usec = 0)
#define timerisset(a) ((a)->tv_sec || (a)->tv_usec)
#endif
#define timersub(a, b, r) do { (r)->tv_sec = (a)->tv_sec - (b)->tv_sec; (r)->tv_usec = (a)->tv_usec - (b)->tv_usec; if((r)->tv_usec < 0) { --(r)->tv_sec; (r)->tv_usec += 1000000; } } while(0)
#define timeradd(a, b, r) do { (r)->tv_sec = (a)->tv_sec + (b)->tv_sec; (r)->tv_usec = (a)->tv_usec + (b)->tv_usec; if((r)->tv_usec >= 1000000) { ++(r)->tv_sec; (r)->tv_usec -= 1000000; } } while(0)
#ifdef __cplusplus
extern "C" {
#endif
int gettimeofday(struct timeval *__restrict t, void *__restrict z) __asm__("cmm2_gettimeofday"); int utimes(const char *n, const struct timeval t[2]);
#ifdef __cplusplus
}
#endif
#endif
