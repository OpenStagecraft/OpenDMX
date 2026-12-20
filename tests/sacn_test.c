#include "sacn.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void be16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = v; }
static void pdu(uint8_t *p, uint16_t n) { be16(p, 0x7000 | n); }
int main(void)
{
    uint8_t packet[638] = {0};
    packet[1] = 16; memcpy(packet + 4, "ASC-E1.17\0\0\0", 12);
    pdu(packet + 16, 622); packet[21] = 4; packet[22] = 42;
    pdu(packet + 38, 600); packet[43] = 2; memcpy(packet + 44, "Source", 7);
    packet[108] = 100; packet[111] = 123; packet[112] = 0x20; be16(packet + 113, 300);
    pdu(packet + 115, 523); packet[117] = 2; packet[118] = 0xa1; packet[122] = 1;
    be16(packet + 123, 513); packet[125] = 0; packet[126] = 99; packet[637] = 77;
    struct odn_sacn_data d;
    assert(odn_sacn_parse(packet, sizeof packet, &d));
    assert(d.universe == 300 && d.priority == 100 && d.sequence == 123 && d.options == 0x20);
    assert(d.value_count == 513 && d.values[0] == 0 && d.values[1] == 99 && d.values[512] == 77 && d.cid[0] == 42);
    for (size_t n = 0; n < sizeof packet; ++n) assert(!odn_sacn_parse(packet, n, &d));
    uint8_t original = packet[16]; packet[16] ^= 0x10; assert(!odn_sacn_parse(packet, sizeof packet, &d)); packet[16] = original;
    packet[39]--; assert(!odn_sacn_parse(packet, sizeof packet, &d)); packet[39]++;
    packet[117] = 3; assert(!odn_sacn_parse(packet, sizeof packet, &d)); packet[117] = 2;
    packet[122] = 2; assert(!odn_sacn_parse(packet, sizeof packet, &d)); packet[122] = 1;
    packet[108] = 201; assert(!odn_sacn_parse(packet, sizeof packet, &d)); packet[108] = 100;
    be16(packet + 113, 0); assert(!odn_sacn_parse(packet, sizeof packet, &d));
    be16(packet + 113, 64000); assert(!odn_sacn_parse(packet, sizeof packet, &d));
    be16(packet + 113, 1); be16(packet + 123, 514); assert(!odn_sacn_parse(packet, sizeof packet, &d));
    be16(packet + 123, 513);
    /* Exercise every byte of an otherwise valid full-size packet. */
    for (size_t i = 0; i < sizeof packet; ++i) {
        uint8_t saved = packet[i]; packet[i] ^= 0x80;
        if (odn_sacn_parse(packet, sizeof packet, &d)) {
            assert(d.value_count >= 1 && d.value_count <= 513 && d.universe >= 1 && d.universe <= 63999);
            assert(d.values >= packet && d.values + d.value_count <= packet + sizeof packet);
        }
        packet[i] = saved;
    }
    uint8_t short_packet[126] = {0}; memcpy(short_packet, packet, sizeof short_packet);
    pdu(short_packet + 16, 110); pdu(short_packet + 38, 88); pdu(short_packet + 115, 11);
    be16(short_packet + 123, 1);
    assert(odn_sacn_parse(short_packet, sizeof short_packet, &d) && d.value_count == 1);
    assert(!odn_sacn_parse(NULL, 0, &d) && !odn_sacn_parse(short_packet, sizeof short_packet, NULL));
    puts("sACN data parser checks passed");
}
