#include "network_address.h"
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
int main(void)
{
    const uint8_t example[] = {0x12, 0x45, 0x78, 0x98, 0x34, 0x76};
    assert(odn_artnet_automatic_address(example, 0x0010, 2) == UINT32_C(0x02a83476));
    assert(odn_artnet_automatic_address(example, 0x0010, 10) == UINT32_C(0x0aa83476));
    assert(odn_artnet_automatic_address(example, 0xffff, 2) == UINT32_C(0x02963476));
    uint32_t broadcast = 0;
    assert(odn_ipv4_broadcast(0x0201020a, 0xff000000, &broadcast) && broadcast == 0x02ffffff);
    assert(odn_ipv4_broadcast(0xc0a80102, 0xffffff00, &broadcast) && broadcast == 0xc0a801ff);
    assert(!odn_ipv4_broadcast(0xc0a80102, 0xffffffff, &broadcast));
    assert(!odn_ipv4_broadcast(0xc0a80102, 0xfffffffe, &broadcast));
    assert(!odn_ipv4_broadcast(0xc0a80102, 0xff00ff00, &broadcast));
    assert(!odn_ipv4_broadcast(0, 0xff000000, &broadcast));
    assert(!odn_ipv4_broadcast(0x0201020a, 0xff000000, NULL));
    puts("automatic Art-Net address checks passed");
}
