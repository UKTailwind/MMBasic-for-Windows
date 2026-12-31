#ifndef CMM2L_MALLOC_H
#define CMM2L_MALLOC_H
#include <stdlib.h>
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
