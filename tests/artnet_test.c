#include "artnet.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    uint8_t p[18 + 512] = {'A','r','t','-','N','e','t',0, 0,0x50,0,14, 42,3,0x34,0x12,2,0};
    struct odn_artdmx frame;
    p[18] = 17; p[529] = 99;
    assert(odn_artdmx_parse(p, sizeof p, &frame));
    assert(frame.length == 512 && frame.port_address == 0x1234 && frame.sequence == 42 && frame.physical == 3);
    assert(frame.data[0] == 17 && frame.data[511] == 99);
    for (size_t n = 0; n < sizeof p; ++n) assert(!odn_artdmx_parse(p, n, &frame));
    p[0] = 0; assert(!odn_artdmx_parse(p, sizeof p, &frame)); p[0] = 'A';
    p[9] = 0x20; assert(!odn_artdmx_parse(p, sizeof p, &frame)); p[9] = 0x50;
    p[11] = 13; assert(!odn_artdmx_parse(p, sizeof p, &frame)); p[11] = 14;
    p[15] |= 0x80; assert(odn_artdmx_parse(p, sizeof p, &frame) && frame.port_address == 0x1234); p[15] &= 0x7f;
    p[16] = 0; p[17] = 1; assert(!odn_artdmx_parse(p, sizeof p, &frame));
    p[17] = 2; assert(odn_artdmx_parse(p, 20, &frame) && frame.length == 2);
    /* Rejected datagrams must not alter the caller's last valid result. */
    const struct odn_artdmx saved = frame;
    p[17] = 3; assert(!odn_artdmx_parse(p, 20, &frame));
    assert(frame.data == saved.data && frame.length == saved.length &&
           frame.port_address == saved.port_address && frame.sequence == saved.sequence);
    /* The specification recommends even lengths; odd lengths are accepted. */
    assert(odn_artdmx_parse(p, 21, &frame) && frame.length == 3);
    p[16] = 2; p[17] = 1; assert(!odn_artdmx_parse(p, sizeof p, &frame));
    assert(!odn_artdmx_parse(NULL, 0, &frame));
    assert(!odn_artdmx_parse(p, sizeof p, NULL));
    uint8_t poll[] = {'A','r','t','-','N','e','t',0,0,0x20,0,14,0x20,0x10,0x12,0x34,0x05,0x67};
    struct odn_artpoll request;
    for (size_t n = 0; n < 14; ++n) assert(!odn_artpoll_parse(poll, n, &request));
    assert(odn_artpoll_parse(poll, 14, &request));
    assert(request.flags == 0x20 && request.target_top == 0 && request.target_bottom == 0);
    assert(odn_artpoll_parse(poll, 15, &request) && request.target_top == 0x1200);
    assert(odn_artpoll_parse(poll, 17, &request) && request.target_bottom == 0x0500);
    assert(odn_artpoll_parse(poll, sizeof poll, &request));
    assert(request.target_top == 0x1234 && request.target_bottom == 0x0567);
    poll[9] = 0x50; assert(!odn_artpoll_parse(poll, sizeof poll, &request));
    struct odn_artnet_advertisement node = {.ip = {192,168,1,42}, .mac = {2,1,2,3,4,5},
        .name = "A-name-that-is-longer-than-17", .dhcp_configured = true, .reply_counter = 13};
    uint8_t reply[ODN_ARTPOLL_REPLY_SIZE];
    assert(odn_artpoll_reply_build(reply, sizeof reply, &node));
    assert(!memcmp(reply, "Art-Net\0\0\x21", 10));
    assert(!memcmp(reply + 10, node.ip, 4) && reply[14] == 0x36 && reply[15] == 0x19);
    assert(reply[43] == 0 && reply[173] == 0 && reply[174] == 0);
    assert(!memcmp(reply + 201, node.mac, 6) && reply[212] == 0x0f);
    assert(!memcmp(reply + 108, "#0000 [0013]", 12));
    assert(!odn_artpoll_reply_build(reply, sizeof reply - 1, &node));
    node.output_count = 2; node.universes[0] = 0x1234; node.universes[1] = 0x123a;
    assert(odn_artpoll_reply_build(reply, sizeof reply, &node));
    assert(reply[18] == 0x12 && reply[19] == 3 && reply[173] == 2);
    assert(reply[174] == 0x80 && reply[175] == 0x80 && reply[190] == 4 && reply[191] == 10);
    node.input[0] = true;
    assert(odn_artpoll_reply_build(reply, sizeof reply, &node));
    assert(reply[174] == 0x40 && reply[186] == 4 && reply[190] == 0 && reply[175] == 0x80);
    request.flags = 0x20; request.target_bottom = 0x1235; request.target_top = 0x123a;
    assert(odn_artpoll_matches(&request, &node));
    request.target_bottom = 0x1240; assert(!odn_artpoll_matches(&request, &node));
    request.flags = 0; assert(odn_artpoll_matches(&request, &node));
    node.universes[1] = 0x1240; assert(!odn_artpoll_reply_build(reply, sizeof reply, &node));
    puts("ArtDmx parser checks passed");
}
