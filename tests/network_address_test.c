#include "network_address.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    const uint8_t example[] = {0x12, 0x45, 0x78, 0x98, 0x34, 0x76};
    assert(odn_artnet_automatic_address(example, 0x0010, 2) == UINT32_C(0x02a83476));
    assert(odn_artnet_automatic_address(example, 0x0010, 10) == UINT32_C(0x0aa83476));
    assert(odn_artnet_automatic_address(example, 0xffff, 2) == UINT32_C(0x02963476));
    puts("automatic Art-Net address checks passed");
}
