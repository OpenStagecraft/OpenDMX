#include "c_heap.h"
#include <stdint.h>

bool odn_heap_adjust(struct odn_heap_state *state, size_t capacity, intptr_t increment, size_t *previous)
{
    if (!state || !previous) return false;
    if (state->used > capacity) goto fail;
    if (increment >= 0) {
        uintptr_t increase = (uintptr_t)increment;
        if (increase > capacity - state->used) goto fail;
        *previous = state->used;
        state->used += (size_t)increase;
        if (state->used > state->peak) state->peak = state->used;
    } else {
        /* This also handles INTPTR_MIN without signed overflow. */
        uintptr_t decrease = (uintptr_t)(-(increment + 1)) + 1;
        if (decrease > state->used) goto fail;
        *previous = state->used;
        state->used -= (size_t)decrease;
    }
    return true;
fail:
    if (state->failures != UINT32_MAX) ++state->failures;
    return false;
}
