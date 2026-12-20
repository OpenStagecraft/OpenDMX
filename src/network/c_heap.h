#ifndef ODN_C_HEAP_H
#define ODN_C_HEAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* These are program-break bytes, not the size of live malloc allocations. */
struct odn_heap_state {
    size_t used;
    size_t peak;
    uint32_t failures;
};

bool odn_heap_adjust(struct odn_heap_state *state, size_t capacity, intptr_t increment, size_t *previous);
struct odn_heap_state odn_c_heap_stats(void);
size_t odn_c_heap_capacity(void);

#endif
