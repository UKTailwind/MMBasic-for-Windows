#pragma GCC system_header
#include_next <wchar.h>
#ifndef CMM2L_WCHAR_H
#define CMM2L_WCHAR_H
#ifndef __cplusplus
int wcwidth(wchar_t c); int wcswidth(const wchar_t *s, size_t n);
#endif
#endif
