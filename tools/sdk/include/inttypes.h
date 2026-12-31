/* (made by sdk/mkinclude.py) */
#pragma GCC system_header
#ifndef CMM2W_IN
#define CMM2W_IN
#define CMM2W_OUT_inttypes_h
#include <win_on.h>
#elif defined(CMM2W_OUT_inttypes_h)
#define CMM2W_OUT_inttypes_h_AGAIN
#endif
#include_next <inttypes.h>
#ifdef CMM2W_OUT_inttypes_h_AGAIN
#undef CMM2W_OUT_inttypes_h_AGAIN
#elif defined(CMM2W_OUT_inttypes_h)
#undef CMM2W_OUT_inttypes_h
#undef CMM2W_IN
#include <win_off.h>
#endif
