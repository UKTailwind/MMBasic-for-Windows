/* what Windows' C library has and Linux's has not */
#include <ctype.h>
char *strupr(char *s) { for(char *p = s; *p; p++) *p = (char)toupper((unsigned char)*p); return s; }
