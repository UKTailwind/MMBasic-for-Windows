/* (made by sdk/mkinclude.py) */
#pragma GCC system_header
#ifndef CMM2W_IN
#define CMM2W_IN
#define CMM2W_OUT_wchar_h
#include <win_on.h>
#elif defined(CMM2W_OUT_wchar_h)
#define CMM2W_OUT_wchar_h_AGAIN
#endif
#include_next <wchar.h>
#ifdef CMM2W_OUT_wchar_h_AGAIN
#undef CMM2W_OUT_wchar_h_AGAIN
#elif defined(CMM2W_OUT_wchar_h)
#undef CMM2W_OUT_wchar_h
#undef CMM2W_IN
#include <win_off.h>
#endif
#ifndef CMM2W_IN
#ifndef CMM2W_OUT_wchar_h_X
#define CMM2W_OUT_wchar_h_X
#ifdef __cplusplus
extern "C" {
#endif
struct _iobuf;
#undef getwc
#undef getwchar
#undef putwc
#undef putwchar
#undef fgetwc
#undef fputwc
wint_t fgetwc(struct _iobuf *f); wchar_t *fgetws(wchar_t *s, int n, struct _iobuf *f); wint_t fputwc(wchar_t c, struct _iobuf *f); int fputws(const wchar_t *s, struct _iobuf *f);
int fwprintf(struct _iobuf *f, const wchar_t *t, ...); int fwscanf(struct _iobuf *f, const wchar_t *t, ...); wint_t getwc(struct _iobuf *f); wint_t getwchar(void); wint_t putwc(wchar_t c, struct _iobuf *f); wint_t putwchar(wchar_t c);
int swprintf(wchar_t *o, size_t n, const wchar_t *t, ...); int swscanf(const wchar_t *s, const wchar_t *t, ...); wint_t ungetwc(wint_t c, struct _iobuf *f); int vfwprintf(struct _iobuf *f, const wchar_t *t, __builtin_va_list a);
int vswprintf(wchar_t *o, size_t n, const wchar_t *t, __builtin_va_list a); int vwprintf(const wchar_t *t, __builtin_va_list a); int wprintf(const wchar_t *t, ...); int wscanf(const wchar_t *t, ...); int fwide(struct _iobuf *f, int m); int wcwidth(wchar_t c); int wcswidth(const wchar_t *s, size_t n);
int vfwscanf(struct _iobuf *f, const wchar_t *t, __builtin_va_list a); int vswscanf(const wchar_t *s, const wchar_t *t, __builtin_va_list a); int vwscanf(const wchar_t *t, __builtin_va_list a);
#ifdef __cplusplus
}
#endif
#endif
#endif
