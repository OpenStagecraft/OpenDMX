#include "artnet_sources.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    struct odn_artnet_sources s = {0};
    assert(odn_artnet_source_observe(&s, 1, 0, 254, 0xfffffff0u) == ODN_SOURCE_ACCEPT);
    assert(odn_artnet_source_observe(&s, 1, 0, 255, 1) == ODN_SOURCE_ACCEPT);
    assert(odn_artnet_source_observe(&s, 1, 0, 1, 2) == ODN_SOURCE_ACCEPT);
    assert(odn_artnet_source_observe(&s, 1, 0, 1, 3) == ODN_SOURCE_OLD_SEQUENCE);
    assert(odn_artnet_source_observe(&s, 1, 0, 255, 4) == ODN_SOURCE_OLD_SEQUENCE);
    assert(odn_artnet_source_observe(&s, 1, 0, 0, 5) == ODN_SOURCE_ACCEPT);
    assert(odn_artnet_source_observe(&s, 1, 0, 200, 6) == ODN_SOURCE_ACCEPT);
    assert(odn_artnet_source_observe(&s, 1, 1, 1, 7) == ODN_SOURCE_ACCEPT);
    assert(odn_artnet_source_observe(&s, 2, 0, 1, 8) == ODN_SOURCE_LIMIT);
    assert(odn_artnet_source_observe(&s, 1, 0, 201, 9999) == ODN_SOURCE_ACCEPT);
    assert(odn_artnet_source_observe(&s, 2, 0, 1, 10007) == ODN_SOURCE_ACCEPT);
    assert(odn_artnet_source_observe(&s, 1, 0, 5, 20000) == ODN_SOURCE_ACCEPT);
    struct odn_artnet_sources edge = {0};
    assert(odn_artnet_source_observe(&edge, 10, 0, 1, 0) == ODN_SOURCE_ACCEPT);
    assert(odn_artnet_source_observe(&edge, 10, 0, 129, 1) == ODN_SOURCE_OLD_SEQUENCE);
    assert(odn_artnet_source_observe(&edge, 10, 0, 128, 2) == ODN_SOURCE_ACCEPT);
    puts("Art-Net source tracking checks passed");
}
