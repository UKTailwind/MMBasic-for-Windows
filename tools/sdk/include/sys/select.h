/* sys/select.h as newlib has it: select() itself, if a program calls it, is its own (as on the CMM2) */
#ifndef _SYS_SELECT_H
#define _SYS_SELECT_H
#include <string.h>
#ifndef FD_SETSIZE
#define FD_SETSIZE 64
#endif
typedef unsigned int fd_mask;
#define NFDBITS 32
typedef struct fd_set { fd_mask __fds_bits[(FD_SETSIZE + 31) / 32]; } fd_set;
#define fds_bits __fds_bits
#define FD_SET(n, p) ((p)->__fds_bits[(n) >> 5] |= 1u << ((n) & 31))
#define FD_CLR(n, p) ((p)->__fds_bits[(n) >> 5] &= ~(1u << ((n) & 31)))
#define FD_ISSET(n, p) (((p)->__fds_bits[(n) >> 5] >> ((n) & 31) & 1) != 0)
#define FD_ZERO(p) memset((p), 0, sizeof(*(p)))
#define FD_COPY(f, t) (*(t) = *(f))
struct timeval;
#ifdef __cplusplus
extern "C" {
#endif
int select(int n, fd_set *r, fd_set *w, fd_set *e, struct timeval *t);
#ifdef __cplusplus
}
#endif
#endif
