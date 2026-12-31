/* sys/types.h for a program: a file's length and its other numbers as newlib has them, the rest the C library's */
#ifndef CMM2L_TYPES_H
#define CMM2L_TYPES_H
#define _SYS_TYPES_H 1
#include <bits/types.h>
#include <bits/types/time_t.h>
#include <bits/types/clock_t.h>
#include <bits/types/clockid_t.h>
#include <bits/types/timer_t.h>
#include <stddef.h>
#include <stdint.h>
#include <endian.h>
typedef __ssize_t ssize_t;
typedef __pid_t pid_t;
typedef __uid_t uid_t;
typedef __gid_t gid_t;
typedef __mode_t mode_t;
typedef __useconds_t useconds_t;
#define __ssize_t_defined
#define __pid_t_defined
#define __uid_t_defined
#define __gid_t_defined
#define __mode_t_defined
#define __useconds_t_defined
#define __off_t_defined
#define __u_char_defined
#define __dev_t_defined
#define __ino_t_defined
#define __nlink_t_defined
#define __daddr_t_defined
#define __blksize_t_defined
#define __blkcnt_t_defined
#define __suseconds_t_defined
typedef int off_t, suseconds_t, blksize_t, blkcnt_t, dev_t, daddr_t, key_t, id_t; typedef unsigned int nlink_t, ino_t; typedef char *caddr_t;
typedef unsigned char u_char; typedef unsigned short u_short, ushort; typedef unsigned int u_int, u_long, uint, ulong;
typedef unsigned char u_int8_t; typedef unsigned short u_int16_t; typedef unsigned int u_int32_t; typedef uint64_t u_int64_t; typedef int register_t;
typedef unsigned int fsblkcnt_t, fsfilcnt_t;
#include <sys/cdefs.h>
#include <sys/select.h>
#endif
