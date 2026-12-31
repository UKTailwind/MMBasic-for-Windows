/* (made by sdk/mkinclude.py) */
#pragma GCC system_header
#ifndef CMM2W_IN
#define CMM2W_IN
#define CMM2W_OUT_sys_types_h
#include <win_on.h>
#elif defined(CMM2W_OUT_sys_types_h)
#define CMM2W_OUT_sys_types_h_AGAIN
#endif
#include_next <sys/types.h>
#ifdef CMM2W_OUT_sys_types_h_AGAIN
#undef CMM2W_OUT_sys_types_h_AGAIN
#elif defined(CMM2W_OUT_sys_types_h)
#undef CMM2W_OUT_sys_types_h
#undef CMM2W_IN
#include <win_off.h>
#endif
#ifndef CMM2W_IN
#ifndef CMM2W_OUT_sys_types_h_X
#define CMM2W_OUT_sys_types_h_X
#include <stdint.h>
#ifndef CMM2W_TYPES
#define CMM2W_TYPES
typedef unsigned int uid_t, gid_t, nlink_t; typedef int blksize_t, blkcnt_t; typedef char *caddr_t; typedef long suseconds_t;
typedef unsigned char u_char; typedef unsigned short u_short; typedef unsigned int u_int; typedef unsigned long u_long;
typedef unsigned char u_int8_t; typedef unsigned short u_int16_t; typedef unsigned int u_int32_t; typedef unsigned long long u_int64_t;
#include <sys/cdefs.h>
typedef unsigned int fsblkcnt_t, fsfilcnt_t; typedef unsigned int uint; typedef unsigned short ushort; typedef unsigned long ulong;
#endif
#include <sys/select.h>
#endif
#endif
