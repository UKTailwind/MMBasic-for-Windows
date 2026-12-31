/* _ansi.h: newlib's names that programs use */
#ifndef _ANSIDECL_H_
#define _ANSIDECL_H_
#include <sys/cdefs.h>
#define _PTR void *
#define _CONST const
#define _EXFUN(n, p) n p
#define _DEFUN(n, a, p) n(p)
#define _AND ,
#define _NOARGS void
#endif
