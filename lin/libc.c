/* what Windows' C library has and Linux's has not */
#include <ctype.h>
char *strupr(char *s) { for(char *p = s; *p; p++) *p = (char)toupper((unsigned char)*p); return s; }
/* what the modules in this program call the C library's snprintf (tools/sdk/linux/linux.c has one of its own) */
#include <stdarg.h>
#include <stdio.h>
int host_snprintf(char *o, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(o, n, f, a); va_end(a); return r; }
