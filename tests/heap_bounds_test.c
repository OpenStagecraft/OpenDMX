#include "c_heap.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    struct odn_heap_state s = {0};
    size_t prior = 999;
    assert(odn_heap_adjust(&s, 16, 0, &prior) && prior == 0);
    assert(odn_heap_adjust(&s, 16, 10, &prior) && prior == 0 && s.used == 10 && s.peak == 10);
    assert(!odn_heap_adjust(&s, 16, 7, &prior) && s.used == 10 && s.failures == 1);
    assert(odn_heap_adjust(&s, 16, 6, &prior) && prior == 10 && s.peak == 16);
    assert(!odn_heap_adjust(&s, 16, 1, &prior) && s.used == 16);
    assert(odn_heap_adjust(&s, 16, -10, &prior) && prior == 16 && s.used == 6 && s.peak == 16);
    assert(!odn_heap_adjust(&s, 16, INTPTR_MIN, &prior) && s.used == 6);
    assert(!odn_heap_adjust(&s, 16, -7, &prior) && s.used == 6);
    assert(odn_heap_adjust(&s, 16, -6, &prior) && s.used == 0);
    assert(!odn_heap_adjust(&s, 16, INTPTR_MAX, &prior) && s.used == 0);
    s.failures = UINT32_MAX;
    assert(!odn_heap_adjust(&s, 16, -1, &prior) && s.failures == UINT32_MAX);
    assert(!odn_heap_adjust(NULL, 16, 1, &prior));
    puts("C heap bounds checks passed");
    return 0;
}
