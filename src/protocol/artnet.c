#include "artnet.h"
#include <string.h>
#include <stdio.h>
#include "odn_artnet_identity.h"

static void text_field(uint8_t *dest, size_t capacity, const char *text)
{
    if (!text) return;
    size_t i = 0;
    while (i + 1 < capacity && text[i]) { dest[i] = (uint8_t)text[i]; ++i; }
}
bool odn_artpoll_matches(const struct odn_artpoll *poll, const struct odn_artnet_advertisement *node)
{
    if (!poll || !node || node->output_count > ODN_ARTNET_MAX_PORTS) return false;
    if (!(poll->flags & 0x20)) return true;
    for (unsigned i = 0; i < node->output_count; ++i)
        if (node->universes[i] >= poll->target_bottom && node->universes[i] <= poll->target_top) return true;
    return false;
}
bool odn_artpoll_reply_build(uint8_t *out, size_t size, const struct odn_artnet_advertisement *node)
{
    if (!out || !node || size < ODN_ARTPOLL_REPLY_SIZE || node->output_count > ODN_ARTNET_MAX_PORTS) return false;
    uint16_t prefix = node->output_count ? node->universes[0] & 0x7ff0 : 0;
    for (unsigned i = 0; i < node->output_count; ++i)
        if (node->universes[i] > 0x7fff || (node->universes[i] & 0x7ff0) != prefix) return false;
    memset(out, 0, ODN_ARTPOLL_REPLY_SIZE);
    memcpy(out, "Art-Net", 8); out[9] = 0x21;
    memcpy(out + 10, node->ip, 4); out[14] = 0x36; out[15] = 0x19;
    out[18] = prefix >> 8; out[19] = (prefix >> 4) & 0x0f;
    /* Global OEM code used for development; obtain a product code for release. */
    out[20] = ODN_ARTNET_OEM_CODE >> 8; out[21] = ODN_ARTNET_OEM_CODE & 0xff;
    text_field(out + 26, 18, node->name);
    text_field(out + 44, 64, node->name);
    char report[64];
    snprintf(report, sizeof report, "#0000 [%04u] Development", node->reply_counter % 10000u);
    text_field(out + 108, 64, report);
    out[173] = node->output_count;
    for (unsigned i = 0; i < node->output_count; ++i) {
        if (node->input[i]) {
            out[174 + i] = 0x40; /* DMX input to Art-Net. */
            out[178 + i] = node->good_input[i];
            out[186 + i] = node->universes[i] & 0x0f;
        } else {
            out[174 + i] = 0x80; /* Art-Net to DMX output. */
            out[182 + i] = node->good_output[i];
            out[190 + i] = node->universes[i] & 0x0f;
        }
    }
    memcpy(out + 201, node->mac, 6);
    memcpy(out + 207, node->ip, 4);
    out[211] = node->bind_index ? node->bind_index : 1;
    out[212] = 0x0d | (node->dhcp_configured ? 0x02 : 0); /* 15-bit, DHCP capable, web. */
    return true;
}

bool odn_artpoll_parse(const uint8_t *p, size_t size, struct odn_artpoll *out)
{
    static const uint8_t id[8] = {'A','r','t','-','N','e','t',0};
    if (!p || !out || size < 14 || memcmp(p, id, sizeof id) ||
        p[8] != 0 || p[9] != 0x20 || (((uint16_t)p[10] << 8) | p[11]) < 14)
        return false;
    /* ArtPoll fields added in newer revisions default to zero when absent. */
    struct odn_artpoll result = { .flags = p[12], .diagnostic_priority = p[13] };
    if (size > 14) result.target_top = (uint16_t)p[14] << 8;
    if (size > 15) result.target_top |= p[15];
    if (size > 16) result.target_bottom = (uint16_t)p[16] << 8;
    if (size > 17) result.target_bottom |= p[17];
    *out = result;
    return true;
}

bool odn_artdmx_parse(const uint8_t *packet, size_t size, struct odn_artdmx *out)
{
    static const uint8_t id[8] = {'A','r','t','-','N','e','t',0};
    if (!packet || !out || size < 18 || memcmp(packet, id, sizeof id) ||
        packet[8] != 0x00 || packet[9] != 0x50 ||
        (((uint16_t)packet[10] << 8) | packet[11]) < 14)
        return false;
    const uint16_t length = ((uint16_t)packet[16] << 8) | packet[17];
    if (length < 2 || length > 512 || size - 18 < length)
        return false;
    const struct odn_artdmx parsed = {
        .port_address = ((uint16_t)(packet[15] & 0x7f) << 8) | packet[14],
        .length = length, .sequence = packet[12], .physical = packet[13],
        .data = packet + 18
    };
    *out = parsed;
    return true;
}
