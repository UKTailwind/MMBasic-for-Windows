/* regex.h as newlib has it. As on the CMM2 there are no routines behind it in the SDK: a program brings its own */
#ifndef _REGEX_H_
#define _REGEX_H_
#include <sys/types.h>
typedef off_t regoff_t;
typedef struct { int re_magic; size_t re_nsub; const char *re_endp; struct re_guts *re_g; } regex_t;
typedef struct { regoff_t rm_so, rm_eo; } regmatch_t;
#define REG_BASIC 0
#define REG_EXTENDED 1
#define REG_ICASE 2
#define REG_NOSUB 4
#define REG_NEWLINE 8
#define REG_NOSPEC 16
#define REG_PEND 32
#define REG_DUMP 128
enum { REG_NOMATCH = 1, REG_BADPAT, REG_ECOLLATE, REG_ECTYPE, REG_EESCAPE, REG_ESUBREG, REG_EBRACK, REG_EPAREN, REG_EBRACE, REG_BADBR, REG_ERANGE, REG_ESPACE, REG_BADRPT, REG_EMPTY, REG_ASSERT, REG_INVARG };
#define REG_ATOI 255
#define REG_ITOA 256
#define REG_NOTBOL 1
#define REG_NOTEOL 2
#define REG_STARTEND 4
#define REG_TRACE 256
#define REG_LARGE 512
#define REG_BACKR 1024
#ifdef __cplusplus
extern "C" {
#endif
int regcomp(regex_t *__restrict p, const char *__restrict s, int f); size_t regerror(int e, const regex_t *__restrict p, char *__restrict b, size_t n);
int regexec(const regex_t *__restrict p, const char *__restrict s, size_t n, regmatch_t m[], int f); void regfree(regex_t *p);
#ifdef __cplusplus
}
#endif
#endif
