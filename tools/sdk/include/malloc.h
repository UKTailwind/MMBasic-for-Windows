/* (made by sdk/mkinclude.py) */
#pragma GCC system_header
#ifndef CMM2W_IN
#define CMM2W_IN
#define CMM2W_OUT_malloc_h
#include <win_on.h>
#elif defined(CMM2W_OUT_malloc_h)
#define CMM2W_OUT_malloc_h_AGAIN
#endif
#include_next <malloc.h>
#ifdef CMM2W_OUT_malloc_h_AGAIN
#undef CMM2W_OUT_malloc_h_AGAIN
#elif defined(CMM2W_OUT_malloc_h)
#undef CMM2W_OUT_malloc_h
#undef CMM2W_IN
#include <win_off.h>
#endif
#ifndef CMM2W_IN
#ifndef CMM2W_OUT_malloc_h_X
#define CMM2W_OUT_malloc_h_X
#ifdef __cplusplus
extern "C" {
#endif
/* newlib's: what the heap has */
struct mallinfo { size_t arena, ordblks, smblks, hblks, hblkhd, usmblks, fsmblks, uordblks, fordblks, keepcost; };
struct mallinfo mallinfo(void); int malloc_trim(size_t pad); size_t malloc_usable_size(void *p);
#ifdef __cplusplus
}
#endif
#endif
#endif
