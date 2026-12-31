#ifndef CMM2W_UNISTD_H
#define CMM2W_UNISTD_H
#include <stddef.h>
#include <sys/types.h>
#include <signal.h>
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
#ifdef __cplusplus
extern "C" {
#endif
#ifndef CMM2W_SSIZE
#define CMM2W_SSIZE
#endif
int read(int fd, void *p, size_t n); int write(int fd, const void *p, size_t n); int close(int fd); off_t lseek(int fd, off_t o, int w); int isatty(int fd);
int unlink(const char *n); int rmdir(const char *n); int chdir(const char *n); char *getcwd(char *b, size_t n); int access(const char *n, int m); int dup(int fd); int dup2(int a, int b);
int fsync(int fd); void sync(void); int ftruncate(int fd, off_t n); int truncate(const char *n, off_t l); int usleep(useconds_t us); unsigned sleep(unsigned s); pid_t getpid(void); pid_t getppid(void);
int pipe(int fd[2]); pid_t fork(void); pid_t vfork(void); int execv(const char *n, char *const a[]); int execvp(const char *n, char *const a[]); int execve(const char *n, char *const a[], char *const e[]);
void _exit(int c) __attribute__((noreturn)); int link(const char *a, const char *b); int symlink(const char *a, const char *b); int readlink(const char *n, char *b, size_t l);
int getopt(int argc, char *const argv[], const char *o); extern char *optarg; extern int optind, opterr, optopt; int fchmod(int fd, mode_t m); int chown(const char *n, uid_t u, gid_t g);
uid_t getuid(void); uid_t geteuid(void); gid_t getgid(void); gid_t getegid(void); unsigned alarm(unsigned s); int pause(void); void *sbrk(ptrdiff_t n); long sysconf(int n); int getpagesize(void);
int gethostname(char *b, size_t n); char *getlogin(void); char *ttyname(int fd);
#define _SC_PAGESIZE 1
#define _SC_NPROCESSORS_ONLN 2
#define _SC_OPEN_MAX 4
extern char **environ;
#ifdef __cplusplus
}
#endif
#endif
