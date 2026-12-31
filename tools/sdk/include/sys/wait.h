#ifndef CMM2W_WAIT_H
#define CMM2W_WAIT_H
#include <sys/types.h>
#define WNOHANG 1
#define WIFEXITED(s) (((s) & 0x7F) == 0)
#define WEXITSTATUS(s) (((s) >> 8) & 0xFF)
#define WIFSIGNALED(s) 0
#define WTERMSIG(s) 0
#ifdef __cplusplus
extern "C" {
#endif
pid_t wait(int *s); pid_t waitpid(pid_t p, int *s, int o);
#ifdef __cplusplus
}
#endif
#endif
