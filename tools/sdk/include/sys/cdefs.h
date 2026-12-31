/* sys/cdefs.h: newlib's names that programs use */
#ifndef CMM2W_CDEFS
#define CMM2W_CDEFS
#ifdef __ELF__                          /* (Linux: its own headers need theirs) */
#include_next <sys/cdefs.h>
#undef __BEGIN_DECLS
#undef __END_DECLS
#endif
#ifdef __cplusplus
#define __BEGIN_DECLS extern "C" {
#define __END_DECLS }
#else
#define __BEGIN_DECLS
#define __END_DECLS
#endif
#ifndef __unreachable
#define __unreachable() __builtin_unreachable()
#endif
#ifndef __unused
#define __unused __attribute__((__unused__))
#endif
#ifndef __used
#define __used __attribute__((__used__))
#endif
#ifndef __packed
#define __packed __attribute__((__packed__))
#endif
#ifndef __aligned
#define __aligned(x) __attribute__((__aligned__(x)))
#endif
#ifndef __section
#define __section(x) __attribute__((__section__(x)))
#endif
#ifndef __predict_true
#define __predict_true(x) __builtin_expect((x), 1)
#endif
#ifndef __predict_false
#define __predict_false(x) __builtin_expect((x), 0)
#endif
#ifndef __dead2
#define __dead2 __attribute__((__noreturn__))
#endif
#ifndef __pure2
#define __pure2 __attribute__((__const__))
#endif
#ifndef __noinline
#define __noinline __attribute__((__noinline__))
#endif
#ifndef __restrict_arr
#define __restrict_arr 
#endif
#endif
