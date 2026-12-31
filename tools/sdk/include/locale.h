/* (made by sdk/mkinclude.py) */
#pragma GCC system_header
#ifndef CMM2W_IN
#define CMM2W_IN
#define CMM2W_OUT_locale_h
#include <win_on.h>
#elif defined(CMM2W_OUT_locale_h)
#define CMM2W_OUT_locale_h_AGAIN
#endif
#pragma push_macro("__CHAR_UNSIGNED__")
#undef __CHAR_UNSIGNED__
#include_next <locale.h>
#ifdef CMM2W_OUT_locale_h_AGAIN
#undef CMM2W_OUT_locale_h_AGAIN
#elif defined(CMM2W_OUT_locale_h)
#undef CMM2W_OUT_locale_h
#undef CMM2W_IN
#include <win_off.h>
#endif
#pragma pop_macro("__CHAR_UNSIGNED__")
