/* iconv.h as newlib has it. As on the CMM2 a program brings the routines */
#ifndef _ICONV_H_
#define _ICONV_H_
#include <stddef.h>
typedef void *iconv_t;
#ifdef __cplusplus
extern "C" {
#endif
iconv_t iconv_open(const char *to, const char *from);
size_t iconv(iconv_t c, char **__restrict in, size_t *__restrict inleft, char **__restrict out, size_t *__restrict outleft); int iconv_close(iconv_t c);
#ifdef __cplusplus
}
#endif
#endif
