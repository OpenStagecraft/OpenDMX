#include "c_heap.h"
#include <errno.h>
#include <stdint.h>

/* Newlib's _sbrk_r wrapper reads the syscall-level errno symbol and copies it
 * to its own reentrancy object. Other C libraries expose errno differently. */
#ifdef __NEWLIB__
#undef errno
extern int errno;
#endif

/* Provided by starter.ld. No allocation is permitted from interrupt context. */
extern unsigned char _odn_heap_start, _odn_heap_limit;
static struct odn_heap_state heap;
void *_sbrk(int increment);

size_t odn_c_heap_capacity(void)
{
    return (uintptr_t)&_odn_heap_limit - (uintptr_t)&_odn_heap_start;
}

struct odn_heap_state odn_c_heap_stats(void)
{
    return heap;
}

void *_sbrk(int increment)
{
    size_t previous;
    if (!odn_heap_adjust(&heap, odn_c_heap_capacity(), (intptr_t)increment, &previous)) {
        errno = ENOMEM;
        return (void *)-1;
    }
    return (void *)((uintptr_t)&_odn_heap_start + previous);
}
