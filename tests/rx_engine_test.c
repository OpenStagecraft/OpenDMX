#include "rx_engine.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
struct capture { unsigned count; size_t length; uint8_t data[513]; };
static void deliver(void *ctx, const uint8_t *frame, size_t length)
{ struct capture *c = ctx; ++c->count; c->length = length; memcpy(c->data, frame, length); }
int main(void)
{
    struct odn_rx_engine rx; struct capture c = {0};
    odn_rx_init(&rx, deliver, &c);
    odn_rx_byte(&rx, 99, false); assert(!c.count);
    odn_rx_break(&rx); odn_rx_byte(&rx, 0, false); odn_rx_byte(&rx, 42, false);
    odn_rx_break(&rx); assert(c.count == 1 && c.length == 2 && c.data[0] == 0 && c.data[1] == 42);
    for (unsigned i = 0; i < 513; ++i) odn_rx_byte(&rx, (uint8_t)i, false);
    odn_rx_break(&rx); assert(c.count == 2 && c.length == 513 && c.data[512] == 0);
    odn_rx_byte(&rx, 0, false); odn_rx_byte(&rx, 1, true); odn_rx_break(&rx);
    assert(c.count == 2 && rx.invalid_frames == 1 && rx.errors == 1);
    for (unsigned i = 0; i < 514; ++i) odn_rx_byte(&rx, (uint8_t)i, false);
    odn_rx_break(&rx); assert(c.count == 2 && rx.invalid_frames == 2 && rx.overflows == 1);
    odn_rx_break(&rx); assert(rx.invalid_frames == 3);
    odn_rx_byte(&rx, 0xcc, false); odn_rx_reset(&rx); odn_rx_break(&rx);
    assert(c.count == 2 && rx.invalid_frames == 3);
    odn_rx_byte(&rx, 0xaa, false); odn_rx_break(&rx);
    assert(c.count == 3 && c.length == 1 && c.data[0] == 0xaa);
    odn_rx_byte(&rx, 0, false); odn_rx_byte(&rx, 77, false);
    odn_rx_end(&rx); assert(c.count == 4 && c.length == 2 && c.data[1] == 77);
    odn_rx_end(&rx); odn_rx_byte(&rx, 66, false); assert(c.count == 4);
    puts("DMX receive engine checks passed");
}
