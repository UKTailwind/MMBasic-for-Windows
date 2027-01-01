/* libc.c: the part of the C library that a program for MMBasic for Windows or Linux does not take from the system: files and the console (stdio, open and
   the rest) through the services (syscalls.c, the CMM2 SDK's own), memory from the block it is given (so that every pointer is
   below 2 GB, and all of it goes when it ends), the clock and the time zone MMBasic's. MIT License, as cmm2img.h. */
#include <ctype.h>
#include <errno.h>
#include <getopt.h>
#include <fcntl.h>
#include <limits.h>
#include <locale.h>
#include <langinfo.h>
#include <malloc.h>
#include <math.h>
#include <pwd.h>
#include <signal.h>
#undef signal
#undef raise
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/times.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#include "cmm2.h"
int sys_open(const char *n, int f, int m); int sys_close(int fd); int sys_read(int fd, char *p, int n); int sys_write(int fd, const char *p, int n);
off_t sys_lseek(int fd, off_t o, int w); int sys_isatty(int fd); int sys_unlink(const char *n); int sys_stat(const char *n, struct stat *s); int sys_fstat(int fd, struct stat *s);
void *sys_sbrk(ptrdiff_t n); int sys_gettimeofday(struct timeval *t, void *z); clock_t sys_times(struct tms *t);
int __mingw_vsnprintf(char *o, size_t n, const char *f, va_list a);
#ifdef __ELF__                                  /* (Linux: linux/linux.c has some, and the time's own names are these routines' names) */
int cmm2l_vsnprintf(char *o, size_t n, const char *f, va_list a);
#define __mingw_vsnprintf cmm2l_vsnprintf
#define _time64 time
#define _gmtime64 gmtime
#define _localtime64 localtime
#define _mktime64 mktime
#define _ctime64 ctime
#endif

/* ---- memory: blocks in the order they lie, each with its size and the one before's; the free ones in lists by size ---- */
typedef struct blk { size_t size, before; struct blk *next, *prev; } blk;       /* size: this head included; bit 0: in use */
#define HEAD 16
#define LEAST 48
#define BINS 64
static blk *bin[BINS]; static uint64_t binmap; static blk *last;                /* last: the block that ends the heap */
static char *top; static size_t others;                                         /* top: where it ends, but for a head's room kept free there */
#define SIZE(b) ((b)->size & ~15ull)
#define AFTER(b) ((blk *)((char *)(b) + SIZE(b)))
static int binof(size_t n) { int l = 63 - __builtin_clzll(n); l = (l - 5) * 2 + ((n >> (l - 1)) & 1); return l < 0 ? 0 : l >= BINS ? BINS - 1 : l; }
static void in(blk *b) { int k = binof(b->size); b->prev = NULL; b->next = bin[k]; if(b->next) b->next->prev = b; bin[k] = b; binmap |= 1ull << k; }
static void out(blk *b) {
    int k = binof(b->size);
    if(b->next) b->next->prev = b->prev;
    if(b->prev) b->prev->next = b->next; else if((bin[k] = b->next) == NULL) binmap &= ~(1ull << k);
}
static void link_(blk *b) { if(b != last) AFTER(b)->before = SIZE(b); }
static void split(blk *b, size_t n) {                                           /* b, not in a list, cut to n: the rest is free */
    if(SIZE(b) - n < LEAST) return;
    blk *r = (blk *)((char *)b + n);
    r->size = SIZE(b) - n; r->before = n; b->size = n | (b->size & 1);
    if(b == last) last = r;
    else if(!(AFTER(r)->size & 1)) { blk *a = AFTER(r); out(a); if(a == last) last = r; r->size += a->size; }
    link_(r); in(r);
}
void *malloc(size_t n) {
    if(n > 0x7FFFFFFF) { errno = ENOMEM; return NULL; }
    n = (n + HEAD + 15) & ~15ull; if(n < LEAST) n = LEAST;
    int k = binof(n); blk *b;
    for(b = bin[k]; b && b->size < n; b = b->next) {}
    if(!b) { uint64_t m = k >= 63 ? 0 : binmap & ~((2ull << k) - 1); if(m) b = bin[__builtin_ctzll(m)]; }
    if(b) out(b);
    else {                                                                      /* the heap made longer */
        /* a program may take memory by sbrk itself (the browser's own reserve): then what comes now does not follow the heap's end. All between is made one block in use, whose
           head goes where room was kept for it. (Till 31 December 2026 the heap took it for its own, and wrote there) */
        char *at = sys_sbrk(0), *p; int follows = top && at == top + HEAD;
        size_t have = follows && !(last->size & 1) ? last->size : 0, want = follows ? n - have : n + HEAD + (-(uintptr_t)at & 15), more = want < 0x10000 ? 0x10000 + (want & 15) : (want + 15) & ~15ull;
        if(!follows && (((uintptr_t)at + more) & 15)) more += 16 - (((uintptr_t)at + more) & 15);
        p = sys_sbrk(more);
        if(p == (char *)-1 && more > want) p = sys_sbrk(more = want);
        if(p == (char *)-1) { errno = ENOMEM; return NULL; }
        if(have) { b = last; out(b); b->size += more; }
        else if(follows) { b = (blk *)top; b->size = more; b->before = SIZE(last); last = b; }
        else {
            size_t skip = -(uintptr_t)p & 15; b = (blk *)(p + skip); b->size = (more - skip - HEAD) & ~15ull; b->before = 0;
            if(top) { blk *f = (blk *)top; f->size = (size_t)((char *)b - top) | 1; f->before = SIZE(last); b->before = SIZE(f); others += SIZE(f); }
            last = b;
        }
        top = (char *)last + SIZE(last);
    }
    split(b, n); b->size |= 1;
    return (char *)b + HEAD;
}
void free(void *p) {
    if(!p) return;
    blk *b = (blk *)((char *)p - HEAD), *a;
    b->size &= ~15ull;
    if(b != last && !((a = AFTER(b))->size & 1)) { out(a); if(a == last) last = b; b->size += a->size; }
    if(b->before && !((a = (blk *)((char *)b - b->before))->size & 1)) { out(a); if(b == last) last = a; a->size += b->size; b = a; }
    link_(b); in(b);
}
void *calloc(size_t a, size_t b) { if(b && a > (size_t)-1 / b) return NULL; void *p = malloc(a * b); if(p) memset(p, 0, a * b); return p; }
void *realloc(void *p, size_t n) {
    if(!p) return malloc(n);
    if(!n) { free(p); return NULL; }
    if(n > 0x7FFFFFFF) { errno = ENOMEM; return NULL; }
    blk *b = (blk *)((char *)p - HEAD), *a; size_t w = (n + HEAD + 15) & ~15ull; if(w < LEAST) w = LEAST;
    if(SIZE(b) < w && b != last && !((a = AFTER(b))->size & 1) && SIZE(b) + a->size >= w) { out(a); if(a == last) last = b; b->size += a->size; link_(b); }
    if(SIZE(b) >= w) { split(b, w); return p; }
    void *q = malloc(n); if(!q) return NULL;
    memcpy(q, p, SIZE(b) - HEAD); free(p); return q;
}
struct mallinfo mallinfo(void) {
    struct mallinfo m; memset(&m, 0, sizeof(m));
    if(last) for(blk *b = last; ; b = (blk *)((char *)b - b->before)) {
        size_t n = SIZE(b); m.arena += n;
        if(b->size & 1) m.uordblks += n; else { m.fordblks += n; m.ordblks++; if(b == last) m.keepcost = n; }
        if(!b->before) break;
    }
    m.uordblks -= others; m.arena -= others;
    return m;
}
int malloc_trim(size_t pad) { (void)pad; return 0; }
size_t malloc_usable_size(void *p) { return p ? SIZE((blk *)((char *)p - HEAD)) - HEAD : 0; }
size_t _msize(void *p) { return SIZE((blk *)((char *)p - HEAD)) - HEAD; }
void *memalign(size_t al, size_t n) {
    if(al <= 16) return malloc(n);
    char *p = malloc(n + al + LEAST), *q; if(!p) return NULL;
    if(((uintptr_t)p & (al - 1)) == 0) return p;
    q = (char *)(((uintptr_t)p + LEAST + al - 1) & ~(uintptr_t)(al - 1));
    blk *b = (blk *)(p - HEAD), *c = (blk *)(q - HEAD); size_t f = (char *)c - (char *)b;
    c->size = (SIZE(b) - f) | 1; c->before = f; b->size = f | 1; if(b == last) last = c;
    link_(c); free(p); return q;
}
void *aligned_alloc(size_t a, size_t n) { return memalign(a, n); }
int posix_memalign(void **p, size_t a, size_t n) { return (*p = memalign(a, n)) ? 0 : ENOMEM; }
void *reallocarray(void *p, size_t a, size_t b) { return b && a > (size_t)-1 / b ? NULL : realloc(p, a * b); }
void *sbrk(ptrdiff_t n) { return sys_sbrk(n); }

/* ---- files ---- */
int open(const char *n, int fl, ...) {
    if((fl & O_CREAT) && (fl & O_EXCL)) { struct stat s; if(sys_stat(n, &s) == 0) { errno = EEXIST; return -1; } }
    if((fl & O_CREAT) && !(fl & (O_TRUNC | O_APPEND)) && (fl & O_ACCMODE)) { struct stat s; if(sys_stat(n, &s) == 0) fl &= ~O_CREAT; }     /* (kept, as POSIX has it) */
    return sys_open(n, fl, 0666);
}
int close(int fd) { return sys_close(fd); }
int read(int fd, void *p, size_t n) { return sys_read(fd, p, (int)n); }
int write(int fd, const void *p, size_t n) { return sys_write(fd, p, (int)n); }
off_t lseek(int fd, off_t o, int w) { return sys_lseek(fd, o, w); }
int isatty(int fd) { return sys_isatty(fd); }
int unlink(const char *n) { return sys_unlink(n); }
int remove(const char *n) { return sys_unlink(n); }
int stat(const char *n, struct stat *s) { return sys_stat(n, s); }
int lstat(const char *n, struct stat *s) { return sys_stat(n, s); }
int fstat(int fd, struct stat *s) { return sys_fstat(fd, s); }
int access(const char *n, int m) { struct stat s; (void)m; return sys_stat(n, &s); }
int chmod(const char *n, mode_t m) { (void)m; return access(n, 0); }
int fchmod(int fd, mode_t m) { (void)fd; (void)m; return 0; }
int chown(const char *n, uid_t u, gid_t g) { (void)u; (void)g; return access(n, 0); }
mode_t umask(mode_t m) { (void)m; return 022; }
int dup(int fd) { (void)fd; errno = ENOSYS; return -1; }
int fcntl(int fd, int c, ...) { (void)fd; (void)c; return 0; }
int link(const char *a, const char *b) { (void)a; (void)b; errno = ENOSYS; return -1; }
int symlink(const char *a, const char *b) { (void)a; (void)b; errno = ENOSYS; return -1; }
int readlink(const char *n, char *b, size_t l) { (void)n; (void)b; (void)l; errno = EINVAL; return -1; }
int truncate(const char *n, off_t l) { int fd = open(n, O_RDWR), r; if(fd < 0) return -1; r = ftruncate(fd, l); close(fd); return r; }
int utimes(const char *n, const struct timeval t[2]) { (void)t; return access(n, 0); }
unsigned sleep(unsigned s) { while(s--) usleep(1000000); return 0; }
pid_t getppid(void) { return 0; }
uid_t getuid(void) { return 0; }
uid_t geteuid(void) { return 0; }
gid_t getgid(void) { return 0; }
gid_t getegid(void) { return 0; }
unsigned alarm(unsigned s) { (void)s; return 0; }
int pause(void) { return -1; }
int getpagesize(void) { return 4096; }
long sysconf(int n) { return n == _SC_PAGESIZE ? 4096 : n == _SC_OPEN_MAX ? 11 : 1; }
int gethostname(char *b, size_t n) { strlcpy(b, "mmbasic", n); return 0; }
char *getlogin(void) { return "mmbasic"; }
char *ttyname(int fd) { return sys_isatty(fd) ? "/dev/console" : NULL; }
char *realpath(const char *p, char *o) { if(!o && !(o = malloc(260))) return NULL; if(p[0] && p[1] == ':') strlcpy(o, p, 260); else if(!getcwd(o, 260)) return NULL; else if(strcmp(p, ".")) { strlcat(o, "/", 260); strlcat(o, p, 260); } return o; }

/* ---- stdio ---- */
enum { F_RD = 1, F_WR = 2, F_EOF = 4, F_ERR = 8, F_LINE = 16, F_NONE = 32, F_OWN = 64, F_OUT = 128, F_USED = 256, F_APP = 512, F_MEM = 1024 };
static int stdwrite(struct _reent *r, void *c, const char *p, int n) { (void)r; return sys_write(((FILE *)c)->fd, p, n); }
static unsigned char outb[1024], inb[256];
FILE cmm2_std[3] = {{0, F_RD | F_USED, sizeof(inb), 0, 0, 0, inb}, {1, F_WR | F_USED | F_LINE, sizeof(outb), 0, 0, 0, outb, ._cookie = &cmm2_std[1], ._write = stdwrite}, {2, F_WR | F_USED | F_NONE, ._cookie = &cmm2_std[2], ._write = stdwrite}};
static FILE *files;
FILE *cmm2_std_at(int n) { return &cmm2_std[n]; }
static int put_all(FILE *f, const unsigned char *p, int n) {
    if(f->flags & F_MEM) { int k = f->max - f->at < n ? (int)(f->max - f->at) : n; memcpy(f->path + f->at, p, k); f->at += k; return k == n; }
    if(f->flags & F_APP) sys_lseek(f->fd, 0, SEEK_END);
    while(n > 0) { int k = f->_write ? f->_write(NULL, f->_cookie, (const char *)p, n) : sys_write(f->fd, (const char *)p, n); if(k <= 0) { f->flags |= F_ERR; return 0; } p += k; n -= k; }
    return 1;
}
static int flush1(FILE *f) {
    int r = 1;
    if((f->flags & F_OUT) && f->pos) { r = put_all(f, f->buf, f->pos); f->pos = 0; }
    f->flags &= ~F_OUT;
    return r ? 0 : EOF;
}
int fflush(FILE *f) {
    if(f) return (f->flags & F_OUT) ? flush1(f) : 0;
    int r = flush1(&cmm2_std[1]);
    for(f = files; f; f = f->next) if(f->flags & F_OUT) r |= flush1(f);
    return r;
}
static int buffer(FILE *f) {
    if(!f->buf && !(f->flags & F_NONE)) { f->size = 4096; if((f->buf = malloc(f->size))) f->flags |= F_OWN; else f->flags |= F_NONE; }
    if(!f->buf) { f->buf = f->back + 7; f->size = 1; }
    return 1;
}
static void unread(FILE *f) {                                                   /* the file's place put back to the reader's */
    int k = f->len - f->pos + f->nback;
    if(k && f->fd > 2) { if(f->flags & F_MEM) f->at -= k; else sys_lseek(f->fd, -k, SEEK_CUR); }
    f->len = f->pos = f->nback = 0;
}
static int fill(FILE *f) {
    if(!(f->flags & F_RD)) { f->flags |= F_ERR; errno = EBADF; return 0; }
    if(f->flags & F_OUT) flush1(f);
    if(f->fd == 0 && f != &cmm2_std[1]) flush1(&cmm2_std[1]);
    buffer(f);
    int n;
    if(f->flags & F_MEM) { n = f->max - f->at < f->size ? (int)(f->max - f->at) : f->size; memcpy(f->buf, f->path + f->at, n); f->at += n; }
    else n = sys_read(f->fd, (char *)f->buf, f->size);
    f->pos = 0; f->len = n > 0 ? n : 0;
    if(n <= 0) f->flags |= n ? F_ERR : F_EOF;
    return n > 0;
}
int fgetc(FILE *f) { if(f->nback) return f->back[--f->nback]; if(f->flags & F_OUT || f->pos >= f->len) if(!fill(f)) return EOF; return f->buf[f->pos++]; }
int getc(FILE *f) { return fgetc(f); }
int getchar(void) { return fgetc(stdin); }
int ungetc(int c, FILE *f) { if(c == EOF || f->nback >= 7) return EOF; f->back[f->nback++] = (unsigned char)c; f->flags &= ~F_EOF; return (unsigned char)c; }
static int startout(FILE *f) {
    if(!(f->flags & F_WR)) { f->flags |= F_ERR; errno = EBADF; return 0; }
    if(!(f->flags & F_OUT)) { unread(f); f->flags |= F_OUT; f->flags &= ~F_EOF; if(!(f->flags & F_NONE)) buffer(f); }
    return 1;
}
size_t fwrite(const void *v, size_t s, size_t n, FILE *f) {
    size_t t = s * n, i; const unsigned char *p = v;
    if(!t || !startout(f)) return 0;
    if(f->flags & F_NONE) return put_all(f, p, (int)t) ? n : 0;
    if(f->flags & F_LINE) {
        for(i = 0; i < t; i++) { f->buf[f->pos++] = p[i]; if(p[i] == '\n' || f->pos == f->size) { if(!put_all(f, f->buf, f->pos)) { f->pos = 0; return i / s; } f->pos = 0; } }
        return n;
    }
    if(t >= (size_t)(f->size - f->pos)) { if(f->pos) { if(!put_all(f, f->buf, f->pos)) { f->pos = 0; return 0; } f->pos = 0; } if(t >= (size_t)f->size) return put_all(f, p, (int)t) ? n : 0; }
    memcpy(f->buf + f->pos, p, t); f->pos += (int)t;
    return n;
}
int fputc(int c, FILE *f) { unsigned char b = (unsigned char)c; if((f->flags & (F_OUT | F_LINE | F_NONE)) == F_OUT && f->pos < f->size - 1) { f->buf[f->pos++] = b; return b; } return fwrite(&b, 1, 1, f) == 1 ? b : EOF; }
int putc(int c, FILE *f) { return fputc(c, f); }
#ifndef CMM2_USERLIB
int putchar(int c) { return fputc(c, stdout); }
#endif
int fputs(const char *s, FILE *f) { size_t n = strlen(s); return !n || fwrite(s, 1, n, f) == n ? 0 : EOF; }
#ifndef CMM2_USERLIB
int puts(const char *s) { return fputs(s, stdout) < 0 || fputc('\n', stdout) < 0 ? EOF : 0; }
#endif
size_t fread(void *v, size_t s, size_t n, FILE *f) {
    size_t t = s * n, g = 0; unsigned char *p = v;
    if(!t) return 0;
    while(g < t && f->nback) p[g++] = f->back[--f->nback];
    if(f->flags & F_OUT) flush1(f);
    while(g < t) {
        if(f->pos < f->len) { size_t k = (size_t)(f->len - f->pos) < t - g ? (size_t)(f->len - f->pos) : t - g; memcpy(p + g, f->buf + f->pos, k); f->pos += (int)k; g += k; }
        else if(t - g >= 4096 && f->fd > 2 && (f->flags & F_RD) && !(f->flags & F_MEM)) {      /* (a big piece straight to its place) */
            int k = sys_read(f->fd, (char *)p + g, t - g > 0x40000000 ? 0x40000000 : (int)(t - g));
            if(k <= 0) { f->flags |= k ? F_ERR : F_EOF; break; }
            g += k;
        } else if(!fill(f)) break;
    }
    return g / s;
}
char *fgets(char *s, int n, FILE *f) { int i = 0, c = EOF; while(i < n - 1 && (c = fgetc(f)) != EOF) { s[i++] = (char)c; if(c == '\n') break; } if(!i || (c == EOF && (f->flags & F_ERR))) return NULL; s[i] = 0; return s; }
char *gets(char *s) { char *p = s; int c; while((c = getchar()) != EOF && c != '\n') *p++ = (char)c; if(c == EOF && p == s) return NULL; *p = 0; return s; }
long getdelim(char **l, size_t *n, int d, FILE *f) {
    size_t i = 0; int c;
    if(!*l || !*n) { *n = 128; if(!(*l = realloc(*l, *n))) return -1; }
    while((c = fgetc(f)) != EOF) { if(i + 2 > *n) { char *p = realloc(*l, *n * 2); if(!p) return -1; *l = p; *n *= 2; } (*l)[i++] = (char)c; if(c == d) break; }
    if(!i) return -1;
    (*l)[i] = 0; return (long)i;
}
long getline(char **l, size_t *n, FILE *f) { return getdelim(l, n, '\n', f); }
int fseeko(FILE *f, off_t o, int w) {
    if(f->flags & F_OUT) flush1(f); else if(w == SEEK_CUR) unread(f);
    f->len = f->pos = f->nback = 0; f->flags &= ~F_EOF;
    if(f->flags & F_MEM) { long a = w == SEEK_SET ? o : w == SEEK_CUR ? f->at + o : f->max + o; if(a < 0 || a > f->max) { errno = EINVAL; return -1; } f->at = a; return 0; }
    return sys_lseek(f->fd, o, w) < 0 ? -1 : 0;
}
int fseek(FILE *f, long o, int w) { return fseeko(f, o, w); }
off_t ftello(FILE *f) { off_t a = f->flags & F_MEM ? f->at : sys_lseek(f->fd, 0, SEEK_CUR); if(a < 0) return -1; return f->flags & F_OUT ? a + f->pos : a - (f->len - f->pos) - f->nback; }
long ftell(FILE *f) { return ftello(f); }
void rewind(FILE *f) { fseeko(f, 0, SEEK_SET); f->flags &= ~F_ERR; }
int fgetpos(FILE *f, fpos_t *p) { *p = ftell(f); return *p < 0 ? -1 : 0; }
int fsetpos(FILE *f, const fpos_t *p) { return fseek(f, *p, SEEK_SET); }
int feof(FILE *f) { return !!(f->flags & F_EOF); }
int ferror(FILE *f) { return !!(f->flags & F_ERR); }
void clearerr(FILE *f) { f->flags &= ~(F_EOF | F_ERR); }
int fileno(FILE *f) { return f->fd; }
int setvbuf(FILE *f, char *b, int m, size_t n) {
    fflush(f); if(f->flags & F_OWN) free(f->buf);
    f->flags &= ~(F_OWN | F_LINE | F_NONE); f->pos = f->len = 0; f->buf = NULL; f->size = 0;
    if(m == _IONBF) f->flags |= F_NONE; else { if(m == _IOLBF) f->flags |= F_LINE; if(b && n) { f->buf = (unsigned char *)b; f->size = (int)n; } else if(n) { f->buf = malloc(n); f->size = (int)n; if(f->buf) f->flags |= F_OWN; } }
    f->flags &= ~F_OUT;
    return 0;
}
void setbuf(FILE *f, char *b) { setvbuf(f, b, b ? _IOFBF : _IONBF, BUFSIZ); }
void setlinebuf(FILE *f) { setvbuf(f, NULL, _IOLBF, 0); }
static int mode(const char *m, int *fl) {
    int plus = strchr(m, '+') != NULL;
    if(*m == 'r') { *fl = plus ? F_RD | F_WR : F_RD; return plus ? O_RDWR : O_RDONLY; }
    if(*m == 'w') { *fl = plus ? F_RD | F_WR : F_WR; return (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC; }
    if(*m == 'a') { *fl = (plus ? F_RD | F_WR : F_WR) | F_APP; return (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_APPEND; }
    errno = EINVAL; return -1;
}
static FILE *made(int fd, int fl) { FILE *f = calloc(1, sizeof(FILE)); if(!f) return NULL; f->fd = fd; f->flags = fl | F_USED; f->next = files; files = f; return f; }
FILE *fopen(const char *n, const char *m) { int fl, o = mode(m, &fl), fd; if(o < 0 || (fd = open(n, o, 0666)) < 0) return NULL; FILE *f = made(fd, fl); if(!f) close(fd); return f; }
FILE *fdopen(int fd, const char *m) { int fl; if(mode(m, &fl) < 0) return NULL; return fd >= 0 && fd < 3 ? &cmm2_std[fd] : made(fd, fl); }
FILE *fmemopen(void *b, size_t n, const char *m) { int fl; if(mode(m, &fl) < 0) return NULL; FILE *f = made(99, fl | F_MEM); if(f) { f->path = b; f->max = (long)n; } return f; }
int fclose(FILE *f) {
    int r = fflush(f);
    if(f->flags & F_OWN) free(f->buf);
    if(f >= cmm2_std && f < cmm2_std + 3) { if(sys_isatty(f->fd)) return r; r |= sys_close(f->fd); f->pos = f->len = f->nback = 0; f->flags &= ~(F_OWN | F_OUT); f->buf = NULL; return r; }
    if(!(f->flags & F_MEM)) r |= sys_close(f->fd);
    for(FILE **p = &files; *p; p = &(*p)->next) if(*p == f) { *p = f->next; break; }
    free(f); return r ? EOF : 0;
}
FILE *freopen(const char *n, const char *m, FILE *f) {
    int fl, o = mode(m, &fl), fd;
    if(o < 0 || !n) return n ? NULL : f;
    fflush(f); f->pos = f->len = f->nback = 0;
    if((fd = open(n, o, 0666)) < 0) return NULL;
    if(f->fd < 3) { dup2(fd, f->fd); close(fd); } else { sys_close(f->fd); f->fd = fd; }
    f->flags = (f->flags & F_OWN) | fl | F_USED; return f;
}
FILE *tmpfile(void) { char t[24]; return fopen(tmpnam(t), "w+"); }
char *tmpnam(char *s) { static char b[24]; static int n; struct stat st; if(!s) s = b; do sprintf(s, "A:/tmp%05d.tmp", n++ % 100000); while(sys_stat(s, &st) == 0); return s; }
char *mktemp(char *t) { size_t n = strlen(t); struct stat s; if(n < 6) return NULL; for(int k = 0; k < 100000; k++) { char d[8]; sprintf(d, "%06d", (int)((cmm2->micros() + k) % 1000000)); memcpy(t + n - 6, d, 6); if(sys_stat(t, &s)) return t; } return NULL; }
int mkstemp(char *t) { return mktemp(t) ? open(t, O_RDWR | O_CREAT | O_TRUNC) : -1; }
void perror(const char *s) { if(s && *s) fprintf(stderr, "%s: ", s); fprintf(stderr, "%s\n", strerror(errno)); }
#ifndef CMM2_USERLIB
int vsnprintf(char *o, size_t n, const char *f, va_list a) { return __mingw_vsnprintf(o, n, f, a); }
int vsprintf(char *o, const char *f, va_list a) { return vsnprintf(o, 0x7FFFFFFF, f, a); }
int sprintf(char *o, const char *f, ...) { va_list a; va_start(a, f); int r = vsprintf(o, f, a); va_end(a); return r; }
int snprintf(char *o, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(o, n, f, a); va_end(a); return r; }
int vprintf(const char *f, va_list a) { return vfprintf(stdout, f, a); }
int printf(const char *f, ...) { va_list a; va_start(a, f); int r = vfprintf(stdout, f, a); va_end(a); return r; }
#endif
int vfprintf(FILE *o, const char *f, va_list a) {
    char t[512], *p = t; va_list b; va_copy(b, a); int n = vsnprintf(t, sizeof(t), f, a);
    if(n >= (int)sizeof(t)) { if(!(p = malloc((size_t)n + 1))) { va_end(b); return -1; } vsnprintf(p, (size_t)n + 1, f, b); }
    va_end(b); if(n > 0 && fwrite(p, 1, n, o) != (size_t)n) n = -1; if(p != t) free(p); return n;
}
int fprintf(FILE *o, const char *f, ...) { va_list a; va_start(a, f); int r = vfprintf(o, f, a); va_end(a); return r; }
int vasprintf(char **o, const char *f, va_list a) { va_list b; va_copy(b, a); int n = vsnprintf(NULL, 0, f, a); *o = n < 0 ? NULL : malloc((size_t)n + 1); if(*o) vsnprintf(*o, (size_t)n + 1, f, b); else n = -1; va_end(b); return n; }
int asprintf(char **o, const char *f, ...) { va_list a; va_start(a, f); int r = vasprintf(o, f, a); va_end(a); return r; }
int vdprintf(int fd, const char *f, va_list a) { char *s; int n = vasprintf(&s, f, a); if(n >= 0) { sys_write(fd, s, n); free(s); } return n; }
int dprintf(int fd, const char *f, ...) { va_list a; va_start(a, f); int r = vdprintf(fd, f, a); va_end(a); return r; }
int iprintf(const char *f, ...) { va_list a; va_start(a, f); int r = vprintf(f, a); va_end(a); return r; }
int fiprintf(FILE *o, const char *f, ...) { va_list a; va_start(a, f); int r = vfprintf(o, f, a); va_end(a); return r; }
int siprintf(char *o, const char *f, ...) { va_list a; va_start(a, f); int r = vsprintf(o, f, a); va_end(a); return r; }
int sniprintf(char *o, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(o, n, f, a); va_end(a); return r; }

/* scanf: from a file or a string */
typedef struct { FILE *f; const char *s; int n; } src;
static int sg(src *s) { int c = s->f ? fgetc(s->f) : *s->s ? (unsigned char)*s->s++ : EOF; if(c != EOF) s->n++; return c; }
static void sb(src *s, int c) { if(c == EOF) return; s->n--; if(s->f) ungetc(c, s->f); else s->s--; }
static int scan(src *s, const char *f, va_list ap) {
    int got = 0, c = 0;
    for(; *f; f++) {
        if(isspace((unsigned char)*f)) { while(isspace(c = sg(s))) {} sb(s, c); continue; }
        if(*f != '%') { if((c = sg(s)) != (unsigned char)*f) { sb(s, c); return c == EOF && !got ? EOF : got; } continue; }
        int skip = 0, w = 0, sz = 4; f++;
        if(*f == '*') { skip = 1; f++; }
        while(isdigit((unsigned char)*f)) w = w * 10 + *f++ - '0';
        for(;; f++) { if(*f == 'h') sz >>= 1; else if(*f == 'l') sz = sz == 4 ? 5 : 8; else if(*f == 'j' || *f == 'z' || *f == 't' || *f == 'q' || *f == 'L') sz = 8; else break; }
        int k = *f;
        if(k == 'n') { if(!skip) *va_arg(ap, int *) = s->n; continue; }
        if(k != 'c' && k != '[') { while(isspace(c = sg(s))) {} sb(s, c); }
        if(k == '%') { if((c = sg(s)) != '%') { sb(s, c); return c == EOF && !got ? EOF : got; } continue; }
        if(k == 'c') {
            char *o = skip ? NULL : va_arg(ap, char *); if(!w) w = 1;
            for(int i = 0; i < w; i++) { if((c = sg(s)) == EOF) return got ? got : EOF; if(o) *o++ = (char)c; }
            got += !skip; continue;
        }
        if(k == 's' || k == '[') {
            unsigned char set[256]; int neg = 0, i = 0;
            if(k == '[') { memset(set, 0, 256); f++; if(*f == '^') { neg = 1; f++; } const char *b = f; for(; *f && (*f != ']' || f == b); f++) if(f[1] == '-' && f[2] && f[2] != ']' ) { for(int x = (unsigned char)*f; x <= (unsigned char)f[2]; x++) set[x] = 1; f += 2; } else set[(unsigned char)*f] = 1; }
            char *o = skip ? NULL : va_arg(ap, char *);
            while((!w || i < w) && (c = sg(s)) != EOF) { if(k == 's' ? isspace(c) : set[c] == neg) { sb(s, c); break; } if(o) *o++ = (char)c; i++; }
            if(!i) return c == EOF && !got ? EOF : got;
            if(o) *o = 0;
            got += !skip; continue;
        }
        char t[128]; int i = 0, base = k == 'x' || k == 'X' || k == 'p' ? 16 : k == 'o' ? 8 : k == 'i' ? 0 : 10, fl = strchr("aAeEfFgG", k) != NULL;
        if(!w || w > 126) w = 126;
        while(i < w && (c = sg(s)) != EOF) {
            int ok = isdigit(c) || ((c == '+' || c == '-') && (i == 0 || (fl && (t[i - 1] | 32) == 'e')));
            if(fl) ok = ok || c == '.' || ((c | 32) == 'e' && i) || (isalpha(c) && (i == 0 || isalpha((unsigned char)t[i - 1]) || ((c | 32) == 'x' && t[i - 1] == '0')));
            else ok = ok || ((base == 16 || base == 0) && (isxdigit(c) || ((c | 32) == 'x' && i && t[i - 1] == '0')));
            if(!ok) { sb(s, c); break; }
            t[i++] = (char)c;
        }
        t[i] = 0;
        if(!i) return c == EOF && !got ? EOF : got;
        char *e; if(fl) { double v = strtod(t, &e); if(e == t) return got; if(!skip) { if(sz >= 5) *va_arg(ap, double *) = v; else *va_arg(ap, float *) = (float)v; } }
        else { unsigned long long v = k == 'd' || k == 'i' ? (unsigned long long)strtoll(t, &e, base) : strtoull(t, &e, base); if(e == t) return got;
            if(!skip) { void *o = va_arg(ap, void *); if(k == 'p' || sz == 8) *(uint64_t *)o = v; else if(sz >= 4) *(uint32_t *)o = (uint32_t)v; else if(sz == 2) *(uint16_t *)o = (uint16_t)v; else *(uint8_t *)o = (uint8_t)v; } }
        for(int j = i; j > e - t; j--) sb(s, (unsigned char)t[j - 1]);
        got += !skip;
    }
    return got;
}
int vsscanf(const char *s, const char *f, va_list a) { src x = {NULL, s, 0}; return scan(&x, f, a); }
int vfscanf(FILE *i, const char *f, va_list a) { src x = {i, NULL, 0}; return scan(&x, f, a); }
int vscanf(const char *f, va_list a) { return vfscanf(stdin, f, a); }
int sscanf(const char *s, const char *f, ...) { va_list a; va_start(a, f); int r = vsscanf(s, f, a); va_end(a); return r; }
int fscanf(FILE *i, const char *f, ...) { va_list a; va_start(a, f); int r = vfscanf(i, f, a); va_end(a); return r; }
int scanf(const char *f, ...) { va_list a; va_start(a, f); int r = vfscanf(stdin, f, a); va_end(a); return r; }

/* ---- the end ---- */
static void (*ends[64])(void); static int nends;
int atexit(void (*fn)(void)) { if(nends >= 64) return -1; ends[nends++] = fn; return 0; }
void exit(int c) {
    while(nends) ends[--nends]();
    fflush(NULL); while(files) fclose(files);
    _exit(c);
}
void abort(void) { raise(SIGABRT); fflush(NULL); fputs("abort\n", stderr); _exit(134); }
int system(const char *s) { (void)s; errno = ENOSYS; return -1; }
static char *envs[33]; static int nenv = -1;
static void envstart(void) { if(nenv < 0) for(nenv = 0; environ && environ[nenv] && nenv < 31; nenv++) envs[nenv] = environ[nenv]; else return; envs[nenv++] = "BCODE_ONLY=1"; }      /* (for the C compiler: no ARM code, which cannot run here) */
static int envat(const char *n, size_t l) { envstart(); for(int i = 0; i < nenv; i++) if(!strncmp(envs[i], n, l) && envs[i][l] == '=') return i; return -1; }
char *getenv(const char *n) { int i = envat(n, strlen(n)); return i < 0 ? NULL : envs[i] + strlen(n) + 1; }
#ifdef __ELF__
int putenv(char *s) {
#else
int putenv(const char *s) {
#endif
    const char *e = strchr(s, '='); if(!e) return -1; int i = envat(s, e - s); if(i < 0) { if(nenv >= 32) return -1; i = nenv++; } envs[i] = (char *)s; environ = envs; return 0; }
int setenv(const char *n, const char *v, int o) { if(!o && getenv(n)) return 0; char *s = malloc(strlen(n) + strlen(v) + 2); if(!s) return -1; sprintf(s, "%s=%s", n, v); return putenv(s); }
int unsetenv(const char *n) { int i = envat(n, strlen(n)); if(i >= 0) { envs[i] = envs[--nenv]; envs[nenv] = NULL; environ = envs; } return 0; }

/* ---- numbers and text that Windows' library has not, or has otherwise ---- */
static uint64_t rnd = 1;                                                        /* (newlib's generator: the same numbers as a CMM2 gives) */
void srand(unsigned s) { rnd = s; }
int rand(void) { rnd = rnd * 6364136223846793005ull + 1; return (int)((rnd >> 32) & RAND_MAX); }
int rand_r(unsigned *s) { long k, x = *s; if(x == 0) x = 0x12345987; k = x / 127773; x = 16807 * (x - k * 127773) - 2836 * k; if(x < 0) x += 0x7fffffff; *s = x; return (int)(x & RAND_MAX); }
#ifndef __ELF__
long random(void) { return rand(); }
void srandom(unsigned s) { srand(s); }
void srand48(long s) { srand((unsigned)s); }
#endif
double drand48(void) { return rand() / (RAND_MAX + 1.0); }
size_t strlcpy(char *d, const char *s, size_t n) { size_t l = strlen(s); if(n) { size_t k = l < n ? l : n - 1; memcpy(d, s, k); d[k] = 0; } return l; }
size_t strlcat(char *d, const char *s, size_t n) { size_t l = strnlen(d, n); return l == n ? n + strlen(s) : l + strlcpy(d + l, s, n - l); }
char *strdup(const char *s) { size_t n = strlen(s) + 1; char *p = malloc(n); return p ? memcpy(p, s, n) : NULL; }
char *_strdup(const char *s) { return strdup(s); }
char *strndup(const char *s, size_t n) { size_t l = strnlen(s, n); char *p = malloc(l + 1); if(p) { memcpy(p, s, l); p[l] = 0; } return p; }
char *strcasestr(const char *a, const char *b) { size_t n = strlen(b); for(; ; a++) { if(!strncasecmp(a, b, n)) return (char *)a; if(!*a) return NULL; } }
char *strsep(char **s, const char *d) { char *b = *s, *e; if(!b) return NULL; e = b + strcspn(b, d); if(*e) { *e = 0; *s = e + 1; } else *s = NULL; return b; }
char *strtok_r(char *s, const char *d, char **p) { if(!s) s = *p; if(!s) return NULL; s += strspn(s, d); if(!*s) { *p = NULL; return NULL; } char *e = s + strcspn(s, d); if(*e) { *e = 0; *p = e + 1; } else *p = NULL; return s; }
void *memmem(const void *h, size_t hn, const void *n, size_t nn) { const char *p = h; if(!nn) return (void *)h; for(; hn >= nn; p++, hn--) if(!memcmp(p, n, nn)) return (void *)p; return NULL; }
void *mempcpy(void *d, const void *s, size_t n) { return (char *)memcpy(d, s, n) + n; }
char *stpcpy(char *d, const char *s) { size_t n = strlen(s); memcpy(d, s, n + 1); return d + n; }
char *stpncpy(char *d, const char *s, size_t n) { size_t l = strnlen(s, n); memcpy(d, s, l); memset(d + l, 0, n - l); return d + l; }
void *memrchr(const void *s, int c, size_t n) { const unsigned char *p = s; while(n--) if(p[n] == (unsigned char)c) return (void *)(p + n); return NULL; }
char *strchrnul(const char *s, int c) { while(*s && *s != (char)c) s++; return (char *)s; }
int strerror_r(int e, char *b, size_t n) { strlcpy(b, strerror(e), n); return 0; }
void bzero(void *d, size_t n) { memset(d, 0, n); }
void bcopy(const void *s, void *d, size_t n) { memmove(d, s, n); }
int bcmp(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }
char *index(const char *s, int c) { return strchr(s, c); }
char *rindex(const char *s, int c) { return strrchr(s, c); }
int ffs(int v) { return __builtin_ffs(v); }

/* ---- the time: MMBasic's clock is UTC, its zone and daylight saving rule OPTION TIMEZONE's ---- */
int cmm2_gettimeofday(struct timeval *t, void *z) { return sys_gettimeofday(t, z); }
time_t _time64(time_t *t) { struct timeval v; sys_gettimeofday(&v, NULL); if(t) *t = v.tv_sec; return v.tv_sec; }
clock_t clock(void) { return sys_times(NULL); }
clock_t times(struct tms *t) { return sys_times(t); }
static long long civil(long long y, int m, int d) { y -= m <= 2; long long e = (y >= 0 ? y : y - 399) / 400; int yo = (int)(y - e * 400), dy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; return e * 146097 + yo * 365 + yo / 4 - yo / 100 + dy - 719468; }
static void apart(long long t, struct tm *o) {
    long long z = t >= 0 ? t / 86400 : -((86399 - t) / 86400), e; int s = (int)(t - z * 86400), dn = (int)(((z % 7) + 11) % 7), doe, yo, dy, m;
    memset(o, 0, sizeof(*o)); o->tm_hour = s / 3600; o->tm_min = s / 60 % 60; o->tm_sec = s % 60; o->tm_wday = dn; long long day = z;
    z += 719468; e = (z >= 0 ? z : z - 146096) / 146097; doe = (int)(z - e * 146097); yo = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    dy = doe - (365 * yo + yo / 4 - yo / 100); m = (5 * dy + 2) / 153; o->tm_mday = dy - (153 * m + 2) / 5 + 1; o->tm_mon = m < 10 ? m + 2 : m - 10;
    o->tm_year = (int)(yo + e * 400 + (o->tm_mon < 2) - 1900); o->tm_yday = (int)(day - civil(o->tm_year + 1900LL, 1, 1));
}
struct tm *gmtime_r(const time_t *t, struct tm *o) { apart(*t, o); return o; }
struct tm *localtime_r(const time_t *t, struct tm *o) {
    if(cmm2->version < 26) return gmtime_r(t, o);
    int z = cmm2->clock_zone(NULL, 0); static const int tryat[] = {0, 3600, -3600, 1800, -1800};      /* (now's, or the other side of a change) */
    for(int i = 0; i < 5; i++) if(cmm2->clock_to_utc(*t + z + tryat[i]) == *t) { apart(*t + z + tryat[i], o); o->tm_isdst = -1; return o; }
    apart(*t + z, o); return o;
}
static struct tm tmb;
struct tm *_gmtime64(const time_t *t) { return gmtime_r(t, &tmb); }
struct tm *_localtime64(const time_t *t) { return localtime_r(t, &tmb); }
time_t timegm(struct tm *t) {
    int m = t->tm_mon % 12, y = t->tm_year + t->tm_mon / 12; if(m < 0) { m += 12; y--; }
    long long v = (civil(y + 1900LL, m + 1, 1) + t->tm_mday - 1) * 86400 + t->tm_hour * 3600LL + t->tm_min * 60LL + t->tm_sec;
    apart(v, t); return v;
}
time_t _mktime64(struct tm *t) { long long v = timegm(t); if(cmm2->version >= 26) v = cmm2->clock_to_utc(v); time_t u = v; localtime_r(&u, t); return v; }
char *asctime_r(const struct tm *t, char *o) { static const char d[] = "SunMonTueWedThuFriSat", m[] = "JanFebMarAprMayJunJulAugSepOctNovDec"; sprintf(o, "%.3s %.3s%3d %.2d:%.2d:%.2d %d\n", d + t->tm_wday * 3, m + t->tm_mon * 3, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, t->tm_year + 1900); return o; }
static char asb[32];
char *asctime(const struct tm *t) { return asctime_r(t, asb); }
char *ctime_r(const time_t *t, char *o) { struct tm x; return asctime_r(localtime_r(t, &x), o); }
char *_ctime64(const time_t *t) { return ctime_r(t, asb); }
void tzset(void) {}
int stime(const time_t *t) { (void)t; errno = EPERM; return -1; }

/* getopt */
char *optarg; int optind = 1, opterr = 1, optopt;
int getopt(int argc, char *const argv[], const char *o) {
    static int at = 1; const char *p; int c;
    if(at == 1) { if(optind >= argc || argv[optind][0] != '-' || !argv[optind][1]) return -1; if(!strcmp(argv[optind], "--")) { optind++; return -1; } }
    c = optopt = argv[optind][at];
    if(c == ':' || !(p = strchr(o, c))) { if(opterr && *o != ':') fprintf(stderr, "%s: illegal option -- %c\n", argv[0], c); if(!argv[optind][++at]) { optind++; at = 1; } return '?'; }
    if(p[1] == ':') { if(argv[optind][at + 1]) optarg = &argv[optind++][at + 1]; else if(++optind >= argc) { at = 1; if(*o == ':') return ':'; if(opterr) fprintf(stderr, "%s: option requires an argument -- %c\n", argv[0], c); return '?'; } else optarg = argv[optind++]; at = 1; }
    else { if(!argv[optind][++at]) { at = 1; optind++; } optarg = NULL; }
    return c;
}

/* (mingw's mathematics says here that an argument was out of range: errno has been set) */
void __mingw_raise_matherr(int t, const char *n, double a, double b, double r) { (void)t; (void)n; (void)a; (void)b; (void)r; }

/* ---- signals: only those that a program raises itself ---- */
static void (*handler[32])(int);
#undef signal
#undef raise
void (*signal(int n, void (*h)(int)))(int) { void (*o)(int); if(n < 1 || n > 31) { errno = EINVAL; return SIG_ERR; } o = handler[n]; handler[n] = h; return o; }
int raise(int n) {
    if(n < 1 || n > 31) { errno = EINVAL; return -1; }
    if(handler[n] == SIG_IGN) return 0;
    if(handler[n] == SIG_DFL) { if(n == SIGABRT || n == SIGCHLD || n == SIGCONT || n == SIGURG || n == SIGWINCH) return 0; _exit(128 + n); }
    handler[n](n);
    return 0;
}
int sigaction(int n, const struct sigaction *a, struct sigaction *o) {
    if(n < 1 || n > 31) { errno = EINVAL; return -1; }
    if(o) { memset(o, 0, sizeof(*o)); o->sa_handler = handler[n]; }
    if(a) handler[n] = a->sa_handler;
    return 0;
}
int sigemptyset(sigset_t *s) { *s = 0; return 0; }
int sigfillset(sigset_t *s) { *s = ~0ul; return 0; }
int sigaddset(sigset_t *s, int n) { *s |= 1ul << n; return 0; }
int sigdelset(sigset_t *s, int n) { *s &= ~(1ul << n); return 0; }
int sigismember(const sigset_t *s, int n) { return *s >> n & 1; }
int sigprocmask(int how, const sigset_t *s, sigset_t *o) { (void)how; (void)s; if(o) *o = 0; return 0; }
/* ---- no users; the C locale; bytes as wide characters ---- */
struct passwd *getpwuid(uid_t u) { (void)u; return NULL; }
struct passwd *getpwnam(const char *n) { (void)n; return NULL; }
struct passwd *getpwent(void) { return NULL; }
void setpwent(void) {}
void endpwent(void) {}
/* only the C locale, as newlib has: the system's own setlocale is for the whole process, and with "" a computer set to German or French would have
   MMBasic itself read and print numbers with a comma from then on */
static int utf8;                                /* but for its characters, as newlib too: UTF-8 when the program asks for it, by the name or by "" and its own LANG (sc-im does) */
char *setlocale(int c, const char *n) {
    if(n) {
        if(!*n && !((n = getenv("LC_ALL")) && *n) && !((n = getenv("LC_CTYPE")) && *n) && !((n = getenv("LANG")) && *n)) n = "C";
        int u = strstr(n, "UTF-8") != NULL;
        if(!u && strcmp(n, "C") && strcmp(n, "POSIX")) return NULL;
        if(c == LC_CTYPE || c == LC_ALL) utf8 = u;
    }
    return utf8 && (c == LC_CTYPE || c == LC_ALL) ? "C.UTF-8" : "C";
}
char *nl_langinfo(nl_item i) {
    static const char *const s[] = {"US-ASCII", "%a %b %e %H:%M:%S %Y", "%m/%d/%y", "%H:%M:%S", "%I:%M:%S %p", "AM", "PM", "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday",
        "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December",
        "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec", ".", "", "^[yY]", "^[nN]", ""};
    if(i == CODESET && utf8) return "UTF-8";
    return (char *)(i >= CODESET && i <= CRNCYSTR ? s[i - CODESET] : "");
}
/* a wide character is a byte, or in UTF-8 one to four. A byte that is not UTF-8 is taken for the character of that number: text from before, or from elsewhere */
size_t mbrtowc(wchar_t *w, const char *s, size_t n, mbstate_t *st) {
    unsigned v, k = 1, i; (void)st;
    if(!s) return 0;
    if(!n) return (size_t)-2;
    v = (unsigned char)*s;
    if(utf8 && v >= 0xC2 && v < 0xF5) {
        unsigned x = v < 0xE0 ? v & 31 : v < 0xF0 ? v & 15 : v & 7;
        k = v < 0xE0 ? 2 : v < 0xF0 ? 3 : 4;
        for(i = 1; i < k; i++) { if(i >= n) return (size_t)-2; if((s[i] & 0xC0) != 0x80) break; x = x << 6 | (s[i] & 63); }
        if(i == k) v = x; else k = 1;
    }
    if(w) *w = (wchar_t)(sizeof(wchar_t) == 2 && v > 0xFFFF ? 0xFFFD : v);
    return v ? k : 0;
}
size_t wcrtomb(char *s, wchar_t w, mbstate_t *st) {
    unsigned c = (unsigned)w, k = 1; (void)st;
    if(!s) return 1;
    if(!utf8 || c < 0x80) { if(c > 255) { errno = EILSEQ; return (size_t)-1; } *s = (char)c; return 1; }
    if(c >= 0x110000) { errno = EILSEQ; return (size_t)-1; }
    k = c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    for(unsigned i = k - 1; i; i--) { s[i] = (char)(0x80 | (c & 63)); c >>= 6; }
    *s = (char)((0xF00u >> k) | c);
    return k;
}
size_t mbrlen(const char *s, size_t n, mbstate_t *st) { return mbrtowc(NULL, s, n, st); }
int mbsinit(const mbstate_t *st) { (void)st; return 1; }
int mbtowc(wchar_t *w, const char *s, size_t n) { return s ? (int)mbrtowc(w, s, n, NULL) < 0 ? -1 : (int)mbrtowc(w, s, n, NULL) : 0; }
int mblen(const char *s, size_t n) { return mbtowc(NULL, s, n); }
int wctomb(char *s, wchar_t w) { return s ? (int)wcrtomb(s, w, NULL) : 0; }
wint_t btowc(int c) { return c == EOF || (utf8 && (unsigned char)c > 127) ? WEOF : (wint_t)(unsigned char)c; }
int wctob(wint_t c) { return c < (utf8 ? 128u : 256u) ? (int)c : EOF; }
size_t mbsrtowcs(wchar_t *d, const char **s, size_t n, mbstate_t *st) {
    const char *p = *s; size_t i, k; wchar_t w = 0;
    for(i = 0; !d || i < n; i++, p += k) { k = mbrtowc(&w, p, 8, st); if(d) d[i] = w; if(!k) { if(d) *s = NULL; return i; } }
    *s = p; return i;
}
size_t mbstowcs(wchar_t *d, const char *s, size_t n) { return mbsrtowcs(d, &s, n, NULL); }
size_t wcsrtombs(char *d, const wchar_t **s, size_t n, mbstate_t *st) {
    const wchar_t *p = *s; size_t i = 0, k; char b[8];
    for(;; p++) {
        if((k = wcrtomb(b, *p, st)) == (size_t)-1) { if(d) *s = p; return k; }
        if(d && i + k > n) { *s = p; return i; }
        if(d) memcpy(d + i, b, k);
        if(!*p) { if(d) *s = NULL; return i; }
        i += k;
    }
}
size_t wcstombs(char *d, const wchar_t *s, size_t n) { return wcsrtombs(d, &s, n, NULL); }
wint_t fgetwc(FILE *f) {
    char b[4]; int n = 0, c; wchar_t w; size_t k;
    do { if((c = fgetc(f)) == EOF) { if(!n) return WEOF; break; } b[n++] = (char)c; } while((k = mbrtowc(&w, b, n, NULL)) == (size_t)-2);
    if(c == EOF) k = 1;
    if(!k) k = 1;                               /* (a 0) */
    while(n > (int)k) ungetc((unsigned char)b[--n], f);                       /* (not UTF-8 after all: the first byte is the character) */
    return k == 1 ? (wint_t)(unsigned char)b[0] : (wint_t)w;
}
wint_t getwc(FILE *f) { return fgetwc(f); }
wint_t getwchar(void) { return fgetwc(stdin); }
wint_t ungetwc(wint_t c, FILE *f) { char b[4]; size_t k; if(c == WEOF || (k = wcrtomb(b, (wchar_t)c, NULL)) == (size_t)-1) return WEOF; while(k--) if(ungetc((unsigned char)b[k], f) == EOF) return WEOF; return c; }
wint_t fputwc(wchar_t c, FILE *f) { char b[4]; size_t k = wcrtomb(b, c, NULL); if(k == (size_t)-1) { b[0] = '?'; k = 1; } return fwrite(b, 1, k, f) == k ? (wint_t)c : WEOF; }
wint_t putwc(wchar_t c, FILE *f) { return fputwc(c, f); }
wint_t putwchar(wchar_t c) { return fputwc(c, stdout); }
int fputws(const wchar_t *s, FILE *f) { while(*s) if(fputwc(*s++, f) == WEOF) return -1; return 0; }
wchar_t *fgetws(wchar_t *s, int n, FILE *f) { int i = 0; while(i < n - 1) { wint_t c = fgetwc(f); if(c == WEOF) break; s[i++] = c; if(c == '\n') break; } if(!i) return NULL; s[i] = 0; return s; }
int fwide(FILE *f, int m) { (void)f; (void)m; return 0; }
/* wide printing: made as plain text, each wide character as its bytes. (The system's own would lock this library's file as one of its own, and wait for ever) */
static char *narrow(const wchar_t *f) {
    size_t n = wcslen(f), i, k; char *b = malloc(n * 4 + 1), *p = b;
    if(!b) return NULL;
    for(i = 0; i < n; i++) { if((k = wcrtomb(p, f[i], NULL)) == (size_t)-1) { *p = '?'; k = 1; } p += k; }
    *p = 0; return b;
}
int vfwprintf(FILE *o, const wchar_t *f, va_list a) { char *b = narrow(f); if(!b) return -1; int r = vfprintf(o, b, a); free(b); return r; }
int fwprintf(FILE *o, const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vfwprintf(o, f, a); va_end(a); return r; }
int vwprintf(const wchar_t *f, va_list a) { return vfwprintf(stdout, f, a); }
int wprintf(const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vfwprintf(stdout, f, a); va_end(a); return r; }
int vswprintf(wchar_t *o, size_t n, const wchar_t *f, va_list a) {
    char *b = narrow(f), *t; const char *p; va_list c; int k; size_t r;
    if(!b) return -1;
    va_copy(c, a); k = vsnprintf(NULL, 0, b, c); va_end(c);
    if(k < 0 || !(t = malloc((size_t)k + 1))) { free(b); return -1; }
    vsnprintf(t, (size_t)k + 1, b, a); p = t;
    r = n ? mbsrtowcs(o, &p, n, NULL) : 0; if(n && r >= n) o[n - 1] = 0;
    free(t); free(b);
    return !n || r >= n ? -1 : (int)r;          /* (too long is an error here, unlike snprintf) */
}
int swprintf(wchar_t *o, size_t n, const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vswprintf(o, n, f, a); va_end(a); return r; }
#ifndef __linux__
/* (the compiler's wchar.h has programs call them by these names) */
int mw_fwprintf(FILE *, const wchar_t *, ...) __asm__("__mingw_fwprintf"); int mw_fwprintf(FILE *o, const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vfwprintf(o, f, a); va_end(a); return r; }
int mw_wprintf(const wchar_t *, ...) __asm__("__mingw_wprintf"); int mw_wprintf(const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vfwprintf(stdout, f, a); va_end(a); return r; }
int mw_swprintf(wchar_t *, size_t, const wchar_t *, ...) __asm__("__mingw_swprintf"); int mw_swprintf(wchar_t *o, size_t n, const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vswprintf(o, n, f, a); va_end(a); return r; }
int mw_vfwprintf(FILE *, const wchar_t *, va_list) __asm__("__mingw_vfwprintf"); int mw_vfwprintf(FILE *o, const wchar_t *f, va_list a) { return vfwprintf(o, f, a); }
int mw_vwprintf(const wchar_t *, va_list) __asm__("__mingw_vwprintf"); int mw_vwprintf(const wchar_t *f, va_list a) { return vfwprintf(stdout, f, a); }
int mw_vswprintf(wchar_t *, size_t, const wchar_t *, va_list) __asm__("__mingw_vswprintf"); int mw_vswprintf(wchar_t *o, size_t n, const wchar_t *f, va_list a) { return vswprintf(o, n, f, a); }
#endif
/* (what the C++ library's exceptions ask for: there is one thread) */
int _CRT_MT = 0;
int __mingwthr_key_dtor(unsigned long k, void (*d)(void *)) { (void)k; (void)d; return 0; }
/* ---- newlib's own, that programs use ---- */
void explicit_bzero(void *d, size_t n) { volatile char *p = d; while(n--) *p++ = 0; }
void *_sbrk(ptrdiff_t n) { return sys_sbrk(n); }
void *reallocf(void *p, size_t n) { void *q = realloc(p, n); if(!q && n) free(p); return q; }
pid_t fork(void) { errno = EAGAIN; return -1; }
pid_t vfork(void) { errno = EAGAIN; return -1; }
pid_t wait(int *s) { (void)s; errno = ECHILD; return -1; }
int kill(pid_t p, int s) { (void)p; return raise(s); }
int wcwidth(wchar_t c) {
    if(!c || (c >= 0x300 && c < 0x370) || (c >= 0x200B && c < 0x2010) || (c >= 0x20D0 && c < 0x2100) || (c >= 0xFE00 && c < 0xFE10) || (c >= 0xFE20 && c < 0xFE30)) return 0;
    if(c < 32 || (c >= 127 && c < 160)) return -1;
    return (c >= 0x1100 && c < 0x1160) || (c >= 0x2E80 && c < 0xA4D0 && c != 0x303F) || (c >= 0xAC00 && c < 0xD7A4) || (c >= 0xF900 && c < 0xFB00) || (c >= 0xFE30 && c < 0xFE70) || (c >= 0xFF00 && c < 0xFF61) || (c >= 0xFFE0 && c < 0xFFE7) ? 2 : 1;
}
int wcswidth(const wchar_t *s, size_t n) { int w = 0, k; while(n-- && *s) { if((k = wcwidth(*s++)) < 0) return -1; w += k; } return w; }
static int number(const char **s, int most, int *v) { int n = 0; while(**s == ' ') (*s)++; for(*v = 0; n < most && isdigit((unsigned char)**s); n++) *v = *v * 10 + *(*s)++ - '0'; return n; }
static int named(const char **s, int from, int count, int *v) {                /* a day's or a month's name, whole or its first three letters */
    for(int i = 0; i < count; i++) for(int k = 0; k < 2; k++) {
        const char *w = nl_langinfo(from + i); size_t n = k ? 3 : strlen(w);
        if(!strncasecmp(*s, w, n)) { *s += n; *v = i; return 1; }
    }
    return 0;
}
char *strptime(const char *s, const char *f, struct tm *t) {
    int v, pm = -1;
    for(; *f; f++) {
        if(isspace((unsigned char)*f)) { while(isspace((unsigned char)*s)) s++; continue; }
        if(*f != '%') { if(*s++ != *f) return NULL; continue; }
        if(*++f == 'E' || *f == 'O') f++;
        switch(*f) {
        case '%': if(*s++ != '%') return NULL; break;
        case 'a': case 'A': if(!named(&s, DAY_1, 7, &t->tm_wday)) return NULL; break;
        case 'b': case 'B': case 'h': if(!named(&s, MON_1, 12, &t->tm_mon)) return NULL; break;
        case 'd': case 'e': if(!number(&s, 2, &t->tm_mday) || t->tm_mday < 1 || t->tm_mday > 31) return NULL; break;
        case 'H': case 'k': if(!number(&s, 2, &t->tm_hour) || t->tm_hour > 23) return NULL; break;
        case 'I': case 'l': if(!number(&s, 2, &t->tm_hour) || t->tm_hour < 1 || t->tm_hour > 12) return NULL; break;
        case 'j': if(!number(&s, 3, &v) || v < 1 || v > 366) return NULL; t->tm_yday = v - 1; break;
        case 'm': if(!number(&s, 2, &v) || v < 1 || v > 12) return NULL; t->tm_mon = v - 1; break;
        case 'M': if(!number(&s, 2, &t->tm_min) || t->tm_min > 59) return NULL; break;
        case 'S': if(!number(&s, 2, &t->tm_sec) || t->tm_sec > 61) return NULL; break;
        case 'p': if(!strncasecmp(s, "am", 2)) pm = 0; else if(!strncasecmp(s, "pm", 2)) pm = 1; else return NULL; s += 2; break;
        case 'w': if(!number(&s, 1, &t->tm_wday) || t->tm_wday > 6) return NULL; break;
        case 'y': if(!number(&s, 2, &v)) return NULL; t->tm_year = v < 69 ? v + 100 : v; break;
        case 'Y': if(!number(&s, 4, &v)) return NULL; t->tm_year = v - 1900; break;
        case 's': { char *e; time_t x = strtoll(s, &e, 10); if(e == s) return NULL; s = e; struct tm *l = localtime(&x); if(l) *t = *l; break; }
        case 'n': case 't': while(isspace((unsigned char)*s)) s++; break;
        case 'c': if(!(s = strptime(s, "%a %b %e %H:%M:%S %Y", t))) return NULL; break;
        case 'D': case 'x': if(!(s = strptime(s, "%m/%d/%y", t))) return NULL; break;
        case 'F': if(!(s = strptime(s, "%Y-%m-%d", t))) return NULL; break;
        case 'T': case 'X': if(!(s = strptime(s, "%H:%M:%S", t))) return NULL; break;
        case 'R': if(!(s = strptime(s, "%H:%M", t))) return NULL; break;
        case 'r': if(!(s = strptime(s, "%I:%M:%S %p", t))) return NULL; break;
        default: return NULL;
        }
    }
    if(pm >= 0) t->tm_hour = t->tm_hour % 12 + pm * 12;
    return (char *)s;
}
int optreset;
static int longopt(int argc, char *const argv[], const char *o, const struct option *l, int *which, int alone) {
    char *a = optind < argc ? argv[optind] : NULL; int dash;
    if(!a || a[0] != '-' || !a[1] || !(dash = a[1] == '-' ? 2 : alone ? 1 : 0) || !a[dash]) return getopt(argc, argv, o);
    char *n = a + dash, *e = strchrnul(n, '='); int len = (int)(e - n), k, at = -1, many = 0;
    for(k = 0; l[k].name; k++) if(!strncmp(l[k].name, n, len)) { if((int)strlen(l[k].name) == len) { at = k; many = 0; break; } if(at >= 0) many = 1; at = k; }
    if(dash == 1 && at < 0 && strchr(o, a[1])) return getopt(argc, argv, o);
    optind++; optarg = NULL;
    if(at < 0 || many) { if(opterr && *o != ':') fprintf(stderr, "%s: %s option -- %s\n", argv[0], many ? "ambiguous" : "unknown", n); optopt = 0; return '?'; }
    if(*e) { if(l[at].has_arg == no_argument) { if(opterr && *o != ':') fprintf(stderr, "%s: option doesn't take an argument -- %s\n", argv[0], l[at].name); optopt = l[at].val; return '?'; } optarg = e + 1; }
    else if(l[at].has_arg == required_argument) {
        if(optind >= argc) { optopt = l[at].val; if(*o == ':') return ':'; if(opterr) fprintf(stderr, "%s: option requires an argument -- %s\n", argv[0], l[at].name); return '?'; }
        optarg = argv[optind++];
    }
    if(which) *which = at;
    if(l[at].flag) { *l[at].flag = l[at].val; return 0; }
    return l[at].val;
}
int getopt_long(int argc, char *const argv[], const char *o, const struct option *l, int *which) { return longopt(argc, argv, o, l, which, 0); }
int getopt_long_only(int argc, char *const argv[], const char *o, const struct option *l, int *which) { return longopt(argc, argv, o, l, which, 1); }
