#include "artnet_route.h"
#include <assert.h>
#include <stdio.h>
struct sink { unsigned calls; uint8_t value; size_t length; };
static bool send(void *ctx, unsigned port, const uint8_t *frame, size_t length)
{
    struct sink *s = ctx; assert(frame[0] == 0); ++s->calls; s->value = frame[1]; s->length = length;
    return port != 2;
}
int main(void)
{
    struct odn_artnet_routes r;
    struct odn_artnet_route_group groups[ODN_ROUTE_MAX_PORTS];
    assert(!odn_artnet_routes_init(&r, 0) && !odn_artnet_routes_init(&r, 5));
    assert(odn_artnet_routes_init(&r, 4));
    assert(!odn_artnet_route_match(&r, 0));
    assert(!odn_artnet_route_set(&r, 4, true, 1));
    assert(!odn_artnet_route_set(&r, 0, true, 0x8000));
    assert(odn_artnet_route_set(&r, 0, true, 0x1234));
    assert(odn_artnet_route_set(&r, 1, true, 0x2345));
    assert(odn_artnet_route_set(&r, 2, true, 0x1234));
    assert(odn_artnet_route_set(&r, 3, true, 0x123a));
    assert(odn_artnet_route_match(&r, 0x1234) == 0x05);
    uint8_t payload[512] = {42}; struct sink s = {0};
    struct odn_artdmx dmx = {.port_address = 0x1234, .length = 512, .data = payload};
    assert(odn_artnet_route_dispatch(&r, &dmx, send, &s) == 1);
    assert(s.calls == 2 && s.value == 42 && s.length == 513);
    dmx.port_address = 0x7777; assert(!odn_artnet_route_dispatch(&r, &dmx, send, &s) && s.calls == 2);
    dmx.length = 513; assert(!odn_artnet_route_dispatch(&r, &dmx, send, &s));
    assert(odn_artnet_route_match(&r, 0x2345) == 0x02);
    assert(odn_artnet_route_groups(&r, groups) == 2);
    assert(groups[0].prefix == 0x1230 && groups[0].count == 3);
    assert(groups[0].ports[0] == 0 && groups[0].ports[1] == 2 && groups[0].ports[2] == 3);
    assert(groups[0].universes[2] == 0x123a);
    assert(groups[1].prefix == 0x2340 && groups[1].ports[0] == 1);
    assert(odn_artnet_route_set(&r, 2, false, 0x1234));
    assert(odn_artnet_route_match(&r, 0x1234) == 1);
    assert(odn_artnet_route_groups(&r, groups) == 2 && groups[0].count == 2);
    assert(!odn_artnet_route_set(&r, 0, true, 0xffff));
    assert(odn_artnet_route_match(&r, 0x1234) == 1);
    puts("Art-Net route checks passed");
}
