#include "sacn.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    uint8_t cid[16] = {1}, frame[513] = {0}, packet[638];
    for (size_t i = 1; i < sizeof frame; ++i) frame[i] = (uint8_t)i;
    struct odn_sacn_data parsed;
    assert(!odn_sacn_encode(packet, sizeof packet, cid, "source", 0, 100, 0, frame, 513));
    assert(!odn_sacn_encode(packet, 637, cid, "source", 1, 100, 0, frame, 513));
    assert(!odn_sacn_encode(packet, sizeof packet, cid, "source", 1, 201, 0, frame, 513));
    char longname[65]; memset(longname, 'x', 64); longname[64] = 0;
    assert(!odn_sacn_encode(packet, sizeof packet, cid, longname, 1, 100, 0, frame, 513));
    cid[0] = 0;
    assert(!odn_sacn_encode(packet, sizeof packet, cid, "source", 1, 100, 0, frame, 513));
    cid[0] = 1;
    size_t n = odn_sacn_encode(packet, sizeof packet, cid, "source", 63999, 200, 255, frame, 513);
    assert(n == 638 && odn_sacn_parse(packet, n, &parsed));
    assert(parsed.universe == 63999 && parsed.priority == 200 && parsed.sequence == 255);
    assert(parsed.value_count == 513 && !memcmp(parsed.values, frame, 513));
    assert(!memcmp(parsed.cid, cid, 16) && !strcmp((const char *)parsed.source_name, "source"));
    n = odn_sacn_encode(packet, sizeof packet, cid, "s", 1, 100, 0, frame, 1);
    assert(n == 126 && odn_sacn_parse(packet, n, &parsed) && parsed.value_count == 1);
    puts("sACN encoding checks passed");
}
