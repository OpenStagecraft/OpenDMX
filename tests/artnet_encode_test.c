#include "artnet.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    uint8_t frame[513] = {0}, packet[530];
    for (unsigned i = 1; i < sizeof frame; ++i) frame[i] = (uint8_t)i;
    memset(packet, 0xaa, sizeof packet);
    assert(!odn_artdmx_encode(packet, sizeof packet, 0x8000, 1, 0, frame, 513));
    assert(!odn_artdmx_encode(packet, 529, 1, 1, 0, frame, 513));
    assert(!odn_artdmx_encode(packet, sizeof packet, 1, 1, 0, frame, 1));
    frame[0] = 1;
    assert(!odn_artdmx_encode(packet, sizeof packet, 1, 1, 0, frame, 513));
    frame[0] = 0;
    size_t n = odn_artdmx_encode(packet, sizeof packet, 0x7fff, 255, 2, frame, 513);
    struct odn_artdmx data;
    assert(n == 530 && odn_artdmx_parse(packet, n, &data));
    assert(data.port_address == 0x7fff && data.sequence == 255 && data.physical == 2);
    assert(data.length == 512 && !memcmp(data.data, frame + 1, 512));
    n = odn_artdmx_encode(packet, sizeof packet, 0x123, 0, 1, frame, 4);
    assert(n == 22 && odn_artdmx_parse(packet, n, &data));
    assert(data.length == 4 && !memcmp(data.data, frame + 1, 3) && data.data[3] == 0);
    n = odn_artdmx_encode(packet, sizeof packet, 0, 1, 0, frame, 2);
    assert(n == 20 && packet[18] == 1 && packet[19] == 0);
    puts("ArtDmx encoding checks passed");
}
