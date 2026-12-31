/* Linux: other programs run (SYSTEM), the serial ports' names, the environment */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <limits.h>
#include <unistd.h>
#include <sys/wait.h>
#include "os.h"
#include "lin.h"
extern char **environ;
struct OsRun { pid_t p; int out, over, code, group; char kept[4]; int keptn; };

/* the command as the shell runs it, its words in code page 437; capture: 0 its own business, 1 what it prints, 2 and its errors */
OsRun *OsRunStart(const char *cmd, const char *folder, int capture) {
    char l[3600]; int p[2] = {-1, -1}, r; OsRun *q; pid_t id; posix_spawn_file_actions_t f; posix_spawnattr_t a; sigset_t s;
    char *argv[] = {"sh", "-c", l, NULL};
    WinToUtf8(cmd, l, sizeof(l));
    if(capture && pipe2(p, O_CLOEXEC)) return NULL;
    posix_spawn_file_actions_init(&f); posix_spawnattr_init(&a);
    posix_spawn_file_actions_addchdir_np(&f, folder);
    posix_spawn_file_actions_addopen(&f, 0, "/dev/null", O_RDWR, 0);
    if(capture) posix_spawn_file_actions_adddup2(&f, p[1], 1); else posix_spawn_file_actions_adddup2(&f, 0, 1);
    posix_spawn_file_actions_adddup2(&f, capture == 2 ? 1 : 0, 2);
    sigemptyset(&s); posix_spawnattr_setsigmask(&a, &s);
    sigfillset(&s); posix_spawnattr_setsigdefault(&a, &s);
    posix_spawnattr_setflags(&a, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSID);     /* (a group of its own: all of it can be stopped) */
    r = posix_spawn(&id, "/bin/sh", &f, &a, argv, environ);
    posix_spawn_file_actions_destroy(&f); posix_spawnattr_destroy(&a);
    if(p[1] >= 0) close(p[1]);
    if(r) { OsLog("sh: %s", strerror(r)); if(p[0] >= 0) close(p[0]); return NULL; }
    q = calloc(1, sizeof(*q)); q->p = id; q->out = p[0]; q->group = capture;
    if(p[0] >= 0) fcntl(p[0], F_SETFL, O_NONBLOCK);
    return q;
}
static int Over(OsRun *q) {
    int st;
    if(!q->over && waitpid(q->p, &st, WNOHANG) == q->p) { q->over = 1; q->code = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st); }
    return q->over;
}
/* what it has printed: the bytes, 0 none yet, -1 it has finished */
int OsRunRead(OsRun *q, char *b, int n) {
    char u[4096 + 8]; int over = Over(q), k = q->keptn, got = -1, whole;
    if(q->out >= 0) {
        memcpy(u, q->kept, k);
        got = read(q->out, u + k, n < 4096 ? n : 4096);
        if(got > 0) {                           /* a letter whose bytes have not all come waits for the rest */
            got += k; whole = got;
            for(int i = 1; i <= 3 && i <= got; i++) { unsigned char c = u[got - i]; if(c >= 0xC0) { if(i < (c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2)) whole = got - i; break; } if(c < 0x80) break; }
            q->keptn = got - whole; memcpy(q->kept, u + whole, q->keptn);
            return whole ? WinFromUtf8N(u, whole, b) : 0;
        }
    }
    return over ? -1 : 0;
}
static void *Reap(void *u) { int st; while(waitpid((pid_t)(intptr_t)u, &st, 0) < 0 && errno == EINTR) {} return NULL; }
int OsRunEnd(OsRun *q, int stop) {              /* its exit code; stop: it and all that it started */
    int code;
    if(stop && q->group) kill(-q->p, SIGKILL);
    if(!Over(q)) { if(q->group) { int st; if(waitpid(q->p, &st, 0) == q->p) q->code = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st); } else OsThread(Reap, (void *)(intptr_t)q->p); }
    code = q->code;
    if(q->out >= 0) close(q->out);
    free(q);
    return code;
}
int OsEnv(const char *name, char *b, int n) {
    char u[1024]; const char *v;
    b[0] = 0;
    WinToUtf8(name, u, sizeof(u));
    if((v = getenv(u)) == NULL) return 0;
    WinFromUtf8(v, b, n);                       /* (longer: cut) */
    return 1;
}
/* the program named when MMBasic was started: its whole path, and what follows it; NULL: none */
const char *OsStartFile(const char **args) {
    static const char *const valued[] = {"port", "home", "flash", "log", "wav", "testg2", "testpad", "testfault", "monitor", "large", "compipe", NULL};
    static char path[PATH_MAX], rest[1200]; char dir[PATH_MAX];
    for(int i = 1; i < OsArgc; i++) {
        if(OsArgv[i][0] == '-') {
            for(int k = 0; valued[k]; k++) if(!strcasecmp(OsArgv[i] + 1, valued[k]) && i + 1 < OsArgc && OsArgv[i + 1][0] != '-' && ((strcmp(valued[k], "large") && strcmp(valued[k], "testg2")) || OsArgv[i + 1][0] <= '9')) { i++; break; }
            continue;
        }
        if(!realpath(OsArgv[i], path)) {        /* (not there: as it was given, for the message) */
            if(OsArgv[i][0] == '/' || !getcwd(dir, sizeof(dir))) snprintf(path, sizeof(path), "%s", OsArgv[i]);
            else snprintf(path, sizeof(path), "%.2000s/%.2000s", dir, OsArgv[i]);
        }
        rest[0] = 0;
        while(++i < OsArgc) if(strlen(rest) + strlen(OsArgv[i]) < sizeof(rest) - 2) { if(*rest) strcat(rest, " "); strcat(rest, OsArgv[i]); }
        *args = rest;
        return path;
    }
    return NULL;
}
