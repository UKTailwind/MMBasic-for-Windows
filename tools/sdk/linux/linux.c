/* linux.c: what a program for MMBasic for Linux does not take from Linux's C library, beyond libc.c: where a long matters. A program is compiled
   with a long of 32 bits, as on the CMM2 (build.py), and the C library's has 64: so printf is this one (its %ld takes 32 bits), and strtol and
   the like stop at 32 bits' ends, as they do there. The numbers with a point in them are the C library's own work. MIT License, as cmm2img.h. */
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
typedef __typeof__(sizeof(0)) UL; typedef __typeof__((char *)0 - (char *)0) SL;         /* the C library's long */
int host_snprintf(char *o, size_t n, const char *f, ...);                               /* the C library's snprintf (the loader knows the name) */
long long strtoll_(const char *s, char **e, int b) __asm__("strtoll"); unsigned long long strtoull_(const char *s, char **e, int b) __asm__("strtoull");
typedef struct { char *o; size_t n, at; } out;
static void put(out *o, const char *s, size_t n) { if(o->at < o->n) memcpy(o->o + o->at, s, n < o->n - o->at ? n : o->n - o->at); o->at += n; }
static void pad(out *o, char c, int n) { char b[32]; memset(b, c, sizeof(b)); while(n > 0) { int k = n < 32 ? n : 32; put(o, b, k); n -= k; } }
static void field(out *o, const char *sign, const char *s, int len, int zeros, int width, int left) {
    int k = (int)strlen(sign) + len + zeros;
    if(!left) pad(o, ' ', width - k);
    put(o, sign, strlen(sign)); pad(o, '0', zeros); put(o, s, len);
    if(left) pad(o, ' ', width - k);
}
int cmm2l_vsnprintf(char *dst, size_t size, const char *f, va_list in) {
    out o = {dst, size ? size - 1 : 0, 0}; va_list a; va_copy(a, in);
    for(; *f; f++) {
        if(*f != '%') { const char *b = f; while(f[1] && f[1] != '%') f++; put(&o, b, f + 1 - b); continue; }
        const char *start = f++; int left = 0, plus = 0, space = 0, alt = 0, zero = 0, width = 0, prec = -1, sz = 4, longd = 0;
        for(;; f++) { if(*f == '-') left = 1; else if(*f == '+') plus = 1; else if(*f == ' ') space = 1; else if(*f == '#') alt = 1; else if(*f == '0') zero = 1; else if(*f != '\'') break; }
        if(*f == '*') { width = va_arg(a, int); if(width < 0) left = 1, width = -width; f++; } else while(*f >= '0' && *f <= '9') width = width * 10 + *f++ - '0';
        if(*f == '.') { f++; prec = 0; if(*f == '*') { prec = va_arg(a, int); f++; } else while(*f >= '0' && *f <= '9') prec = prec * 10 + *f++ - '0'; }
        for(;; f++) { if(*f == 'h') sz >>= 1; else if(*f == 'l') sz = sz == 4 ? 5 : 8; else if(*f == 'j' || *f == 'z' || *f == 't' || *f == 'q') sz = 8; else if(*f == 'L') longd = 1, sz = 8; else break; }
        char c = *f, b[72], *p = b + sizeof(b); const char *sign = "";
        switch(c) {
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': case 'p': case 'b': {
            uint64_t v; int neg = 0, k; unsigned base = c == 'o' ? 8 : c == 'b' ? 2 : c == 'x' || c == 'X' || c == 'p' ? 16 : 10;
            if(c == 'p') v = (uintptr_t)va_arg(a, void *), alt = 1;
            else if(c == 'd' || c == 'i') { int64_t s = sz == 8 ? va_arg(a, long long) : va_arg(a, int); if(sz == 2) s = (short)s; else if(sz <= 1) s = (signed char)s; neg = s < 0; v = neg ? 0 - (uint64_t)s : (uint64_t)s; sign = neg ? "-" : plus ? "+" : space ? " " : ""; }
            else { v = sz == 8 ? va_arg(a, unsigned long long) : va_arg(a, unsigned); if(sz == 2) v = (unsigned short)v; else if(sz <= 1) v = (unsigned char)v; }
            if(alt && v && base == 16) sign = c == 'X' ? "0X" : "0x";
            if(c == 'p') sign = "0x";
            if(alt && v && base == 2) sign = "0b";
            if(v || prec) for(uint64_t t = v; ; ) { *--p = (c == 'X' ? "0123456789ABCDEF" : "0123456789abcdef")[t % base]; if(!(t /= base)) break; }
            k = (int)(b + sizeof(b) - p);
            if(alt && base == 8 && (k == 0 || *p != '0') && prec <= k) prec = k + 1;
            field(&o, sign, p, k, prec > k ? prec - k : prec < 0 && zero && !left && width > k + (int)strlen(sign) ? width - k - (int)strlen(sign) : 0, width, left);
            break;
        }
        case 'c': b[0] = (char)va_arg(a, int); field(&o, "", b, 1, 0, width, left); break;
        case 'C': case 'S': sz = 5; __attribute__((fallthrough));
        case 's': {
            if(sz >= 5) {                                                   /* (wide characters: a byte each, as fputwc has them) */
                const wchar_t *w = va_arg(a, const wchar_t *); int n = 0; if(!w) w = L"(null)";
                while(w[n] && (prec < 0 || n < prec)) n++;
                if(!left) pad(&o, ' ', width - n);
                for(int i = 0; i < n; i++) { char x = w[i] < 256 ? (char)w[i] : '?'; put(&o, &x, 1); }
                if(left) pad(&o, ' ', width - n);
                break;
            }
            const char *s = va_arg(a, const char *); if(!s) s = "(null)";
            field(&o, "", s, (int)(prec < 0 ? strlen(s) : strnlen(s, prec)), 0, width, left); break;
        }
        case 'n': { void *q = va_arg(a, void *); if(sz == 8) *(uint64_t *)q = o.at; else if(sz >= 4) *(int *)q = (int)o.at; else if(sz == 2) *(short *)q = (short)o.at; else *(char *)q = (char)o.at; break; }
        case 'a': case 'A': case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': {
            char g[24], t[128], *q = g, *big = t; int n, w = width;
            *q++ = '%'; if(left) *q++ = '-'; if(plus) *q++ = '+'; if(space) *q++ = ' '; if(alt) *q++ = '#'; if(zero) *q++ = '0';
            *q++ = '*'; if(prec >= 0) *q++ = '.', *q++ = '*';
            if(longd) *q++ = 'L';
            *q++ = c; *q = 0;
            if(longd) {
                long double v = va_arg(a, long double);
                n = prec >= 0 ? host_snprintf(t, sizeof(t), g, w, prec, v) : host_snprintf(t, sizeof(t), g, w, v);
                if(n >= (int)sizeof(t) && (big = malloc((size_t)n + 1))) prec >= 0 ? host_snprintf(big, (size_t)n + 1, g, w, prec, v) : host_snprintf(big, (size_t)n + 1, g, w, v);
            } else {
                double v = va_arg(a, double);
                n = prec >= 0 ? host_snprintf(t, sizeof(t), g, w, prec, v) : host_snprintf(t, sizeof(t), g, w, v);
                if(n >= (int)sizeof(t) && (big = malloc((size_t)n + 1))) prec >= 0 ? host_snprintf(big, (size_t)n + 1, g, w, prec, v) : host_snprintf(big, (size_t)n + 1, g, w, v);
            }
            if(big && n > 0) put(&o, big, n);
            if(big && big != t) free(big);
            break;
        }
        case '%': put(&o, "%", 1); break;
        case 0: f--; __attribute__((fallthrough));
        default: put(&o, start, f + 1 - start);
        }
    }
    va_end(a);
    if(size) dst[o.at < size - 1 ? o.at : size - 1] = 0;
    return o.at > 0x7FFFFFFF ? -1 : (int)o.at;
}
/* ---- a long's ends are 32 bits' ---- */
SL strtol(const char *s, char **e, int b) { long long v = strtoll_(s, e, b); if(v > 0x7FFFFFFFll) { errno = ERANGE; return 0x7FFFFFFF; } if(v < -0x80000000ll) { errno = ERANGE; return -0x7FFFFFFF - 1; } return v; }
UL strtoul(const char *s, char **e, int b) {
    const char *p = s; char *end; unsigned long long v; int neg;
    while(*p == ' ' || (*p >= 9 && *p <= 13)) p++;
    neg = *p == '-'; v = strtoull_(neg ? p + 1 : p, &end, b);
    if(e) *e = end == (neg ? p + 1 : p) ? (char *)s : end;
    if(v > 0xFFFFFFFFull) { errno = ERANGE; return 0xFFFFFFFFu; }
    return neg ? (unsigned)-(unsigned)v : (unsigned)v;
}
SL atol(const char *s) { return strtol(s, NULL, 10); }
int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
/* (the names that C++ has them by, which older C libraries lack) */
SL isoc23_strtol(const char *s, char **e, int b) __asm__("__isoc23_strtol"); SL isoc23_strtol(const char *s, char **e, int b) { return strtol(s, e, b); }
UL isoc23_strtoul(const char *s, char **e, int b) __asm__("__isoc23_strtoul"); UL isoc23_strtoul(const char *s, char **e, int b) { return strtoul(s, e, b); }
long long isoc23_strtoll(const char *s, char **e, int b) __asm__("__isoc23_strtoll"); long long isoc23_strtoll(const char *s, char **e, int b) { return strtoll_(s, e, b); }
unsigned long long isoc23_strtoull(const char *s, char **e, int b) __asm__("__isoc23_strtoull"); unsigned long long isoc23_strtoull(const char *s, char **e, int b) { return strtoull_(s, e, b); }
SL random(void) { return rand(); }
void srandom(unsigned s) { srand(s); }
void srand48(SL s) { srand((unsigned)s); }
/* ---- the end of a program is not MMBasic's ---- */
void __assert_fail(const char *what, const char *file, unsigned int line, const char *fn) { fflush(NULL); fprintf(stderr, "%s:%u: %s: assertion failed: %s\n", file, line, fn, what); abort(); }
void *__dso_handle;
int __cxa_atexit(void (*f)(void *), void *a, void *d) { (void)f; (void)a; (void)d; return 0; }
/* ---- no other programs, as on the CMM2: these must not become Linux's own ---- */
FILE *popen(const char *c, const char *m) { (void)c; (void)m; errno = ENOSYS; return NULL; }
int pclose(FILE *f) { (void)f; errno = ENOSYS; return -1; }
int execl(const char *n, const char *a, ...) { (void)n; (void)a; errno = ENOSYS; return -1; }
int execlp(const char *n, const char *a, ...) { (void)n; (void)a; errno = ENOSYS; return -1; }
SL pread(int fd, void *p, size_t n, int at) { return lseek(fd, at, SEEK_SET) < 0 ? -1 : read(fd, p, n); }
SL pwrite(int fd, const void *p, size_t n, int at) { return lseek(fd, at, SEEK_SET) < 0 ? -1 : write(fd, p, n); }
pid_t getpid(void) { return 1; }
/* wide printing: the format is plain characters, and what it writes a byte each (fputwc) */
int vfwprintf(FILE *o, const wchar_t *f, va_list a) { char b[512], *p = b; size_t n = wcslen(f), i; if(n >= sizeof(b) && !(p = malloc(n + 1))) return -1; for(i = 0; i <= n; i++) p[i] = f[i] < 256 ? (char)f[i] : '?'; int r = vfprintf(o, p, a); if(p != b) free(p); return r; }
int fwprintf(FILE *o, const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vfwprintf(o, f, a); va_end(a); return r; }
int vwprintf(const wchar_t *f, va_list a) { return vfwprintf(stdout, f, a); }
int wprintf(const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vfwprintf(stdout, f, a); va_end(a); return r; }
