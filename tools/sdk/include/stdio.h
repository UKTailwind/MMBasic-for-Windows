/* stdio.h for a program for MMBasic for Windows (sdk/libc.c): files are MMBasic's, through its services, as on the CMM2 */
#ifndef CMM2W_STDIO_H
#define CMM2W_STDIO_H
#include <stddef.h>
#include <stdarg.h>
#include <sys/types.h>
/* (the first names are the library's own; _write and _cookie as in newlib: a program may put its own _write in) */
struct _reent;
#define _READ_WRITE_RETURN_TYPE int
#define _READ_WRITE_BUFSIZE_TYPE int
struct _iobuf {
    int fd, flags, size, pos, len, nback; unsigned char *buf, back[8]; struct _iobuf *next; long at, max; char *path;
    void *_cookie; int (*_write)(struct _reent *r, void *cookie, const char *p, int n);
};
#ifndef _FILE_DEFINED
#define _FILE_DEFINED
typedef struct _iobuf FILE;
#endif
#define _STDSTREAM_DEFINED
#define _STDIO_DEFINED
#define _WSTDIO_DEFINED
#define _INC_STDIO
typedef long fpos_t;
#define EOF (-1)
#define BUFSIZ 1024
#define FILENAME_MAX 260
#define FOPEN_MAX 11
#define L_tmpnam 24
#define TMP_MAX 1000
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
#ifdef __cplusplus
extern "C" {
#endif
#define stdin  ((FILE *)cmm2_std_at(0))
#define stdout ((FILE *)cmm2_std_at(1))
#define stderr ((FILE *)cmm2_std_at(2))
FILE *cmm2_std_at(int n);
FILE *fopen(const char *n, const char *m); FILE *freopen(const char *n, const char *m, FILE *f); FILE *fdopen(int fd, const char *m); int fclose(FILE *f); int fflush(FILE *f);
size_t fread(void *p, size_t s, size_t n, FILE *f); size_t fwrite(const void *p, size_t s, size_t n, FILE *f);
int fgetc(FILE *f); int getc(FILE *f); int getchar(void); int ungetc(int c, FILE *f); char *fgets(char *s, int n, FILE *f); char *gets(char *s);
int fputc(int c, FILE *f); int putc(int c, FILE *f); int putchar(int c); int fputs(const char *s, FILE *f); int puts(const char *s);
int fseek(FILE *f, long o, int w); long ftell(FILE *f); void rewind(FILE *f); int fseeko(FILE *f, off_t o, int w); off_t ftello(FILE *f);
int fgetpos(FILE *f, fpos_t *p); int fsetpos(FILE *f, const fpos_t *p); int feof(FILE *f); int ferror(FILE *f); void clearerr(FILE *f);
int setvbuf(FILE *f, char *b, int m, size_t n); void setbuf(FILE *f, char *b); void setlinebuf(FILE *f); int fileno(FILE *f);
#define CMM2W_PF(a, b) __attribute__((format(gnu_printf, a, b)))
int printf(const char *f, ...) CMM2W_PF(1, 2); int fprintf(FILE *o, const char *f, ...) CMM2W_PF(2, 3); int vprintf(const char *f, va_list a); int vfprintf(FILE *o, const char *f, va_list a);
int sprintf(char *o, const char *f, ...) CMM2W_PF(2, 3); int vsprintf(char *o, const char *f, va_list a); int snprintf(char *o, size_t n, const char *f, ...) CMM2W_PF(3, 4);
int vsnprintf(char *o, size_t n, const char *f, va_list a); int asprintf(char **o, const char *f, ...) CMM2W_PF(2, 3); int vasprintf(char **o, const char *f, va_list a);
int dprintf(int fd, const char *f, ...) CMM2W_PF(2, 3); int vdprintf(int fd, const char *f, va_list a);
int iprintf(const char *f, ...); int fiprintf(FILE *o, const char *f, ...); int siprintf(char *o, const char *f, ...); int sniprintf(char *o, size_t n, const char *f, ...);
int scanf(const char *f, ...); int fscanf(FILE *i, const char *f, ...); int sscanf(const char *s, const char *f, ...);
int vscanf(const char *f, va_list a); int vfscanf(FILE *i, const char *f, va_list a); int vsscanf(const char *s, const char *f, va_list a);
void perror(const char *s); int remove(const char *n); int rename(const char *a, const char *b); FILE *tmpfile(void); char *tmpnam(char *s);
long getline(char **l, size_t *n, FILE *f); long getdelim(char **l, size_t *n, int d, FILE *f); FILE *fmemopen(void *b, size_t n, const char *m);
#define getc_unlocked getc
#define putc_unlocked putc
#define getchar_unlocked getchar
#define putchar_unlocked putchar
#define flockfile(f) ((void)0)
#define funlockfile(f) ((void)0)
#ifdef __cplusplus
}
#endif
#endif
