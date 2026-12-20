#include "c_heap.h"
#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>

/* Emulate the linker's contiguous bounded region for the syscall wrapper. */
unsigned char _odn_heap_start[1536];
__asm__(".globl _odn_heap_limit\n.set _odn_heap_limit, _odn_heap_start + 1536");
void *_sbrk(int increment);

int main(void)
{
    assert(odn_c_heap_capacity() == 1536);
    assert(_sbrk(16) == _odn_heap_start);
    assert(_sbrk(1520) == _odn_heap_start + 16);
    errno = 0;
    assert(_sbrk(1) == (void *)-1 && errno == ENOMEM);
    struct odn_heap_state state = odn_c_heap_stats();
    assert(state.used == 1536 && state.peak == 1536 && state.failures == 1);
    assert(_sbrk(-1536) == _odn_heap_start + 1536);
    errno = 0;
    assert(_sbrk(-1) == (void *)-1 && errno == ENOMEM);
    assert(_sbrk(INT_MIN) == (void *)-1 && errno == ENOMEM);
    state = odn_c_heap_stats();
    assert(state.used == 0 && state.peak == 1536 && state.failures == 3);
    puts("C runtime sbrk checks passed");
    return 0;
}
