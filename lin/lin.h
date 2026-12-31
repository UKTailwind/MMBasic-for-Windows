/* What the files of lin/ have of one another, besides win/os.h */
#ifndef LIN_H
#define LIN_H
#include <stdint.h>
void OsConsoleRestore(void);                    /* os_con.c: the terminal as it was */
void OsWindowMessage(const char *msg);          /* os_win.c: a message in a window of its own */
void OsThread(void *(*fn)(void *), void *arg);
#include <pthread.h>
pthread_t OsThreadOf(void *(*fn)(void *), void *arg);         /* one to be waited for (pthread_join) */
int OsWaitFor(volatile uint32_t *n, uint32_t was, int ms);      /* until *n is no longer what it was: 0, not in time */
void OsWake(volatile uint32_t *n);              /* adds 1 to it and wakes who waits; from a handler too */
void OsTickWake(void);
void OsPinsEnd(void); void WinPinEdges(void); const char *OsPinSerial(void);        /* os_pins.c, win/pins.c */
#define ORDER() __atomic_thread_fence(__ATOMIC_SEQ_CST)  /* between a ring's place and what is there, a word that says "done" and what was done: an ARM processor keeps no order of its own */
#define setpriority_self(n) syscall(SYS_setpriority, 0, 0, n)       /* (this thread's; refused to most users, and no harm) */
#ifdef __x86_64__
#define PROCESSOR "x86_64.h"
#define MACHINE EM_X86_64
#define RELAX() __builtin_ia32_pause()
#else
#define PROCESSOR "aarch64.h"
#define MACHINE EM_AARCH64
#define RELAX() __asm volatile("yield")
#endif
#ifdef __x86_64__                               /* the registers of what a signal has interrupted */
#define PC(c) (*(unsigned long long *)&(c)->uc_mcontext.gregs[REG_RIP])
#define SP(c) (*(unsigned long long *)&(c)->uc_mcontext.gregs[REG_RSP])
#define ENTRY_SP 8                              /* a function begins with its return address on the stack */
#else
#define PC(c) ((c)->uc_mcontext.pc)
#define SP(c) ((c)->uc_mcontext.sp)
#define ENTRY_SP 0
#endif
#endif
