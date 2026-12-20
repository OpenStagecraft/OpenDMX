MEMORY
{
    rom (rx) : ORIGIN = 0x08002000, LENGTH = 118K
    ram (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}
INCLUDE cortex-m-generic.ld

/* The C runtime heap is separate from lwIP's heap. Leave a fixed region above
 * it for the stack, and fail the link if static RAM grows into either budget.
 * The reserve is not proof of worst-case stack use. */
_odn_heap_start = ALIGN(_ebss, 8);
_odn_heap_limit = _odn_heap_start + 1536;
_odn_stack_reserve_bottom = ORIGIN(ram) + LENGTH(ram) - 6144;
ASSERT(_odn_heap_limit <= _odn_stack_reserve_bottom, "Insufficient RAM for C heap and stack reserve")
