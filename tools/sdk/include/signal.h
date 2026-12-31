/* (made by sdk/mkinclude.py) */
#pragma GCC system_header
#ifndef CMM2W_IN
#define CMM2W_IN
#define CMM2W_OUT_signal_h
#include <win_on.h>
#elif defined(CMM2W_OUT_signal_h)
#define CMM2W_OUT_signal_h_AGAIN
#endif
#include <sys/types.h>
#include_next <signal.h>
#ifdef CMM2W_OUT_signal_h_AGAIN
#undef CMM2W_OUT_signal_h_AGAIN
#elif defined(CMM2W_OUT_signal_h)
#undef CMM2W_OUT_signal_h
#undef CMM2W_IN
#include <win_off.h>
#endif
#ifndef CMM2W_IN
#ifndef CMM2W_OUT_signal_h_X
#define CMM2W_OUT_signal_h_X
#ifdef __cplusplus
extern "C" {
#endif
#undef SIGHUP
#define SIGHUP 1
#undef SIGINT
#define SIGINT 2
#undef SIGQUIT
#define SIGQUIT 3
#undef SIGILL
#define SIGILL 4
#undef SIGTRAP
#define SIGTRAP 5
#undef SIGABRT
#define SIGABRT 6
#undef SIGIOT
#define SIGIOT 6
#undef SIGFPE
#define SIGFPE 8
#undef SIGKILL
#define SIGKILL 9
#undef SIGBUS
#define SIGBUS 10
#undef SIGSEGV
#define SIGSEGV 11
#undef SIGSYS
#define SIGSYS 12
#undef SIGPIPE
#define SIGPIPE 13
#undef SIGALRM
#define SIGALRM 14
#undef SIGTERM
#define SIGTERM 15
#undef SIGURG
#define SIGURG 16
#undef SIGSTOP
#define SIGSTOP 17
#undef SIGTSTP
#define SIGTSTP 18
#undef SIGCONT
#define SIGCONT 19
#undef SIGCHLD
#define SIGCHLD 20
#undef SIGTTIN
#define SIGTTIN 21
#undef SIGTTOU
#define SIGTTOU 22
#undef SIGIO
#define SIGIO 23
#undef SIGWINCH
#define SIGWINCH 24
#undef SIGUSR1
#define SIGUSR1 25
#undef SIGUSR2
#define SIGUSR2 26
#undef NSIG
#define NSIG 32
#undef SIG_BLOCK
#define SIG_BLOCK 1
#undef SIG_UNBLOCK
#define SIG_UNBLOCK 2
#undef SIG_SETMASK
#define SIG_SETMASK 0
#undef SA_RESTART
#define SA_RESTART 268435456
#ifndef CMM2W_SIGSET
#define CMM2W_SIGSET
typedef unsigned long sigset_t; typedef void (*sighandler_t)(int);
struct sigaction { void (*sa_handler)(int); sigset_t sa_mask; int sa_flags; };
#endif
int sigaction(int s, const struct sigaction *a, struct sigaction *o); int sigemptyset(sigset_t *s); int sigfillset(sigset_t *s); int sigaddset(sigset_t *s, int n); int sigdelset(sigset_t *s, int n);
int sigismember(const sigset_t *s, int n); int sigprocmask(int how, const sigset_t *s, sigset_t *o); int kill(pid_t p, int s);
#ifdef __cplusplus
}
#endif
#endif
#endif
