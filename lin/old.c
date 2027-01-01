/* So that a program made on a new Linux also runs on one from 2022 on (glibc 2.35: Ubuntu 22.04, Mint 21, Debian 12, Fedora 36). The functions here have a newer version
   in a newer C library, which the linker would ask for. build_linux.py's OLD has the linker send every use of them here, those in the C++ library and in SDL too, and
   says what the program needs at the end */
#include <stdarg.h>
#include <stddef.h>
#include <sys/random.h>
#ifdef __aarch64__
#define FIRST "GLIBC_2.17"
#else
#define FIRST "GLIBC_2.2.5"
#endif
#define AT(f) __asm__(".symver old_" #f "," #f "@" FIRST)
double old_fmod(double, double); AT(fmod); double __wrap_fmod(double a, double b) { return old_fmod(a, b); }
float old_atan2f(float, float); AT(atan2f); float __wrap_atan2f(float a, float b) { return old_atan2f(a, b); }
float old_log10f(float); AT(log10f); float __wrap_log10f(float a) { return old_log10f(a); }
float old_sqrtf(float); AT(sqrtf); float __wrap_sqrtf(float a) { return old_sqrtf(a); }
/* (the newer ones of these take 0b101 as a number too, when asked to find the base out: nothing here does) */
long old_strtol(const char *, char **, int) __asm__("strtol"); long __wrap___isoc23_strtol(const char *s, char **e, int b) { return old_strtol(s, e, b); }
long long old_strtoll(const char *, char **, int) __asm__("strtoll"); long long __wrap___isoc23_strtoll(const char *s, char **e, int b) { return old_strtoll(s, e, b); }
unsigned long old_strtoul(const char *, char **, int) __asm__("strtoul"); unsigned long __wrap___isoc23_strtoul(const char *s, char **e, int b) { return old_strtoul(s, e, b); }
unsigned long long old_strtoull(const char *, char **, int) __asm__("strtoull"); unsigned long long __wrap___isoc23_strtoull(const char *s, char **e, int b) { return old_strtoull(s, e, b); }
int old_vsscanf(const char *, const char *, va_list) __asm__("vsscanf");
int __wrap___isoc23_sscanf(const char *s, const char *f, ...) { va_list a; va_start(a, f); int r = old_vsscanf(s, f, a); va_end(a); return r; }
unsigned __wrap_arc4random(void) { unsigned v = 0; while(getrandom(&v, sizeof(v), 0) != sizeof(v)) {} return v; }
