/* signal.h: the numbers newlib has; only those that a program raises itself (libc.c) */
#ifndef CMM2L_SIGNAL_H
#define CMM2L_SIGNAL_H
#define _SIGNAL_H
#include <sys/types.h>
typedef int sig_atomic_t; typedef void (*sighandler_t)(int); typedef unsigned int sigset_t;
#define __sigset_t_defined 1
#define SIG_DFL ((void (*)(int))0)
#define SIG_IGN ((void (*)(int))1)
#define SIG_ERR ((void (*)(int))-1)
#define SIGHUP 1
#define SIGINT 2
#define SIGQUIT 3
#define SIGILL 4
#define SIGTRAP 5
#define SIGABRT 6
#define SIGIOT 6
#define SIGFPE 8
#define SIGKILL 9
#define SIGBUS 10
#define SIGSEGV 11
#define SIGSYS 12
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGURG 16
#define SIGSTOP 17
#define SIGTSTP 18
#define SIGCONT 19
#define SIGCHLD 20
#define SIGTTIN 21
#define SIGTTOU 22
#define SIGIO 23
#define SIGWINCH 24
#define SIGUSR1 25
#define SIGUSR2 26
#define NSIG 32
#define SIG_BLOCK 1
#define SIG_UNBLOCK 2
#define SIG_SETMASK 0
#define SA_RESTART 268435456
struct sigaction { void (*sa_handler)(int); sigset_t sa_mask; int sa_flags; };
#ifdef __cplusplus
extern "C" {
#endif
void (*signal(int n, void (*h)(int)))(int); int raise(int n);
int sigaction(int s, const struct sigaction *a, struct sigaction *o); int sigemptyset(sigset_t *s); int sigfillset(sigset_t *s); int sigaddset(sigset_t *s, int n); int sigdelset(sigset_t *s, int n);
int sigismember(const sigset_t *s, int n); int sigprocmask(int how, const sigset_t *s, sigset_t *o); int kill(pid_t p, int s);
#ifdef __cplusplus
}
#endif
#endif
