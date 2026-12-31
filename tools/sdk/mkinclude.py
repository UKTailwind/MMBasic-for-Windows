#!/usr/bin/env python3
"""Writes sdk/include/win_on.h, win_off.h and the wrappers of the compiler's own headers: a program ported from the CMM2 is not a Windows program,
so the macros that say Windows (_WIN32...) are off in it, but the compiler's headers need them while they are read."""
import os
I = os.path.join(os.path.dirname(os.path.abspath(__file__)), "include")
M = {"_WIN32": 1, "__WIN32": 1, "__WIN32__": 1, "WIN32": 1, "_WIN64": 1, "__WIN64": 1, "__WIN64__": 1, "WIN64": 1, "__MINGW32__": 1, "__MINGW64__": 1, "__MSVCRT__": 1,
     "WINNT": 1, "__WINNT": 1, "__WINNT__": 1}
HIDE = ["gettimeofday", "_ltoa", "_ultoa", "_itoa"]             # what the compiler's headers have otherwise than newlib, or newlib has not
W = lambda n, s: open(os.path.join(I, n), "w", newline="\n").write(s)
W("win_on.h", "#ifndef _FILE_DEFINED\n#define _FILE_DEFINED\nstruct _iobuf;\ntypedef struct _iobuf FILE;\n#endif\n" + "".join("#undef %s\n#define %s %d\n" % (k, k, v) for k, v in M.items()) + "".join("#undef %s\n#define %s win_%s\n" % (n, n, n) for n in HIDE)); W("win_off.h", "".join("#undef %s\n" % n for n in HIDE) + "".join("#undef %s\n" % k for k in M))
EXTRA = {
 "stdlib.h": """#undef environ
#undef rand_r
#undef _environ
extern char **environ;
#undef RAND_MAX
#define RAND_MAX 0x7fffffff                     /* (newlib's: Windows' is 0x7fff) */
int mkstemp(char *t); char *mktemp(char *t); char *realpath(const char *p, char *out);
long random(void); void srandom(unsigned s); int rand_r(unsigned *s);
int setenv(const char *n, const char *v, int over); int unsetenv(const char *n);
int posix_memalign(void **p, size_t a, size_t n); void *aligned_alloc(size_t a, size_t n); void *memalign(size_t a, size_t n);
void *reallocarray(void *p, size_t a, size_t b); void *reallocf(void *p, size_t n); double drand48(void); void srand48(long s);
""", "string.h": """char *strcasestr(const char *a, const char *b); size_t strlcpy(char *d, const char *s, size_t n); size_t strlcat(char *d, const char *s, size_t n);
char *strsep(char **s, const char *d); char *strndup(const char *s, size_t n); void *memmem(const void *h, size_t hn, const void *n, size_t nn);
void *mempcpy(void *d, const void *s, size_t n); char *stpcpy(char *d, const char *s); char *stpncpy(char *d, const char *s, size_t n); void *memrchr(const void *s, int c, size_t n);
char *strchrnul(const char *s, int c); char *strtok_r(char *s, const char *d, char **p); int strcasecmp(const char *a, const char *b);
int strncasecmp(const char *a, const char *b, size_t n); int strerror_r(int e, char *b, size_t n); size_t strnlen(const char *s, size_t n);
void bzero(void *d, size_t n); void bcopy(const void *s, void *d, size_t n); void explicit_bzero(void *d, size_t n); int bcmp(const void *a, const void *b, size_t n); char *index(const char *s, int c); char *rindex(const char *s, int c);
int ffs(int v);
""", "strings.h": "#include <string.h>\n", "time.h": """typedef int clockid_t;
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
""", "sys/types.h": """#include <stdint.h>
#ifndef CMM2W_TYPES
#define CMM2W_TYPES
typedef unsigned int uid_t, gid_t, nlink_t; typedef int blksize_t, blkcnt_t; typedef char *caddr_t; typedef long suseconds_t;
typedef unsigned char u_char; typedef unsigned short u_short; typedef unsigned int u_int; typedef unsigned long u_long;
typedef unsigned char u_int8_t; typedef unsigned short u_int16_t; typedef unsigned int u_int32_t; typedef unsigned long long u_int64_t;
#include <sys/cdefs.h>
typedef unsigned int fsblkcnt_t, fsfilcnt_t; typedef unsigned int uint; typedef unsigned short ushort; typedef unsigned long ulong;
#endif
#include <sys/select.h>
""", "malloc.h": """/* newlib's: what the heap has */
struct mallinfo { size_t arena, ordblks, smblks, hblks, hblkhd, usmblks, fsmblks, uordblks, fordblks, keepcost; };
struct mallinfo mallinfo(void); int malloc_trim(size_t pad); size_t malloc_usable_size(void *p);
""", "math.h": "", "wchar.h": """struct _iobuf;
#undef getwc
#undef getwchar
#undef putwc
#undef putwchar
#undef fgetwc
#undef fputwc
wint_t fgetwc(struct _iobuf *f); wchar_t *fgetws(wchar_t *s, int n, struct _iobuf *f); wint_t fputwc(wchar_t c, struct _iobuf *f); int fputws(const wchar_t *s, struct _iobuf *f);
int fwprintf(struct _iobuf *f, const wchar_t *t, ...); int fwscanf(struct _iobuf *f, const wchar_t *t, ...); wint_t getwc(struct _iobuf *f); wint_t getwchar(void); wint_t putwc(wchar_t c, struct _iobuf *f); wint_t putwchar(wchar_t c);
int swprintf(wchar_t *o, size_t n, const wchar_t *t, ...); int swscanf(const wchar_t *s, const wchar_t *t, ...); wint_t ungetwc(wint_t c, struct _iobuf *f); int vfwprintf(struct _iobuf *f, const wchar_t *t, __builtin_va_list a);
int vswprintf(wchar_t *o, size_t n, const wchar_t *t, __builtin_va_list a); int vwprintf(const wchar_t *t, __builtin_va_list a); int wprintf(const wchar_t *t, ...); int wscanf(const wchar_t *t, ...); int fwide(struct _iobuf *f, int m); int wcwidth(wchar_t c); int wcswidth(const wchar_t *s, size_t n);
int vfwscanf(struct _iobuf *f, const wchar_t *t, __builtin_va_list a); int vswscanf(const wchar_t *s, const wchar_t *t, __builtin_va_list a); int vwscanf(const wchar_t *t, __builtin_va_list a);
""", "signal.h": "".join("#undef %s\n#define %s %d\n" % (n, n, v) for n, v in dict(SIGHUP=1, SIGINT=2, SIGQUIT=3, SIGILL=4, SIGTRAP=5, SIGABRT=6, SIGIOT=6, SIGFPE=8, SIGKILL=9, SIGBUS=10, SIGSEGV=11, SIGSYS=12,
    SIGPIPE=13, SIGALRM=14, SIGTERM=15, SIGURG=16, SIGSTOP=17, SIGTSTP=18, SIGCONT=19, SIGCHLD=20, SIGTTIN=21, SIGTTOU=22, SIGIO=23, SIGWINCH=24, SIGUSR1=25, SIGUSR2=26, NSIG=32, SIG_BLOCK=1, SIG_UNBLOCK=2, SIG_SETMASK=0, SA_RESTART=0x10000000).items()) +
"""#ifndef CMM2W_SIGSET
#define CMM2W_SIGSET
typedef unsigned long sigset_t; typedef void (*sighandler_t)(int);
struct sigaction { void (*sa_handler)(int); sigset_t sa_mask; int sa_flags; };
#endif
int sigaction(int s, const struct sigaction *a, struct sigaction *o); int sigemptyset(sigset_t *s); int sigfillset(sigset_t *s); int sigaddset(sigset_t *s, int n); int sigdelset(sigset_t *s, int n);
int sigismember(const sigset_t *s, int n); int sigprocmask(int how, const sigset_t *s, sigset_t *o); int kill(pid_t p, int s);
"""}
for h in "assert ctype errno float stdarg vadefs inttypes limits locale math signal stddef stdint stdlib string strings time wchar wctype malloc memory fenv complex process sys/types sys/param sys/timeb crtdefs corecrt _mingw".split():
    h += ".h"; m = "CMM2W_OUT_" + "".join(c if c.isalnum() else "_" for c in h); x = EXTRA.get(h, "")
    tail = ""
    if x: tail = "#ifndef CMM2W_IN\n#ifndef %s_X\n#define %s_X\n%s%s%s#endif\n#endif\n" % (m, m, "" if h == "strings.h" else "", x if h in ("strings.h", "sys/types.h") else "#ifdef __cplusplus\nextern \"C\" {\n#endif\n" + x + "#ifdef __cplusplus\n}\n#endif\n", "")
    pre = "#define WIN_PTHREADS_TIME_H\n#include <sys/types.h>\n" if h == "time.h" else "#include <sys/types.h>\n" if h == "signal.h" else '#pragma push_macro("__CHAR_UNSIGNED__")\n#undef __CHAR_UNSIGNED__\n' if h == "locale.h" else ""
    if h == "locale.h": tail = '#pragma pop_macro("__CHAR_UNSIGNED__")\n'
    if h == "limits.h": tail = "#ifndef _POSIX2_RE_DUP_MAX\n#define _POSIX2_RE_DUP_MAX 255\n#endif\n"
    os.makedirs(os.path.dirname(os.path.join(I, h)), exist_ok=True)
    W(h, "/* (made by sdk/mkinclude.py) */\n#pragma GCC system_header\n#ifndef CMM2W_IN\n#define CMM2W_IN\n#define %s\n#include <win_on.h>\n#elif defined(%s)\n#define %s_AGAIN\n#endif\n%s#include_next <%s>\n#ifdef %s_AGAIN\n#undef %s_AGAIN\n#elif defined(%s)\n#undef %s\n#undef CMM2W_IN\n#include <win_off.h>\n#endif\n%s" % (m, m, m, pre, h, m, m, m, m, tail))
W("alloca.h", "/* (made by sdk/mkinclude.py) */\n#pragma once\n#undef alloca\n#define alloca(n) __builtin_alloca(n)\n")
