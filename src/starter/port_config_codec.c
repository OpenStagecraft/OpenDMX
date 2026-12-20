#include "port_config_codec.h"
#include <string.h>
static void put16(uint8_t *p, uint16_t n) { p[0] = (uint8_t)n; p[1] = (uint8_t)(n >> 8); }
static void put32(uint8_t *p, uint32_t n) { put16(p, (uint16_t)n); put16(p + 2, (uint16_t)(n >> 16)); }
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | (uint16_t)p[1] << 8); }
static uint32_t get32(const uint8_t *p) { return (uint32_t)get16(p) | (uint32_t)get16(p + 2) << 16; }
size_t odn_port_configs_encode(uint8_t *out, size_t capacity, const struct odn_port_config *ports, size_t count)
{
    if (!out || !odn_port_configs_valid(ports, count, count)) return 0;
    size_t length = 2 + count * ODN_PORT_CONFIG_WIRE_SIZE;
    if (capacity < length) return 0;
    out[0] = ODN_PORT_CONFIG_CODEC_VERSION; out[1] = (uint8_t)count;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *p = out + 2 + i * ODN_PORT_CONFIG_WIRE_SIZE;
        p[0] = ports[i].enabled ? 1 : 0; p[1] = (uint8_t)ports[i].direction;
        p[2] = (uint8_t)ports[i].protocol; p[3] = (uint8_t)ports[i].merge;
        p[4] = (uint8_t)ports[i].loss; p[5] = (uint8_t)ports[i].switch_action;
        put16(p + 6, ports[i].universe); put16(p + 8, ports[i].slots);
        put32(p + 10, ports[i].refresh_us); put32(p + 14, ports[i].loss_timeout_ms);
        put32(p + 18, ports[i].input_destination);
    }
    return length;
}
bool odn_port_configs_decode(struct odn_port_config *out, size_t count, const uint8_t *data, size_t length)
{
    if (!out || !data || !count || count > ODN_PORT_CONFIG_MAX_PORTS ||
        length != 2 + count * ODN_PORT_CONFIG_WIRE_SIZE ||
        (data[0] != 1 && data[0] != ODN_PORT_CONFIG_CODEC_VERSION) || data[1] != count) return false;
    struct odn_port_config decoded[ODN_PORT_CONFIG_MAX_PORTS] = {0};
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *p = data + 2 + i * ODN_PORT_CONFIG_WIRE_SIZE;
        if (p[0] > 1 || (data[0] == 1 && p[5] != 0)) return false;
        decoded[i].enabled = p[0] != 0; decoded[i].direction = (enum odn_port_direction)p[1];
        decoded[i].protocol = (enum odn_port_protocol)p[2]; decoded[i].merge = (enum odn_port_merge)p[3];
        decoded[i].loss = (enum odn_port_loss)p[4]; decoded[i].universe = get16(p + 6);
        decoded[i].switch_action = data[0] == 1 ? ODN_SWITCH_NONE : (enum odn_switch_action)p[5];
        decoded[i].slots = get16(p + 8); decoded[i].refresh_us = get32(p + 10);
        decoded[i].loss_timeout_ms = get32(p + 14); decoded[i].input_destination = get32(p + 18);
    }
    if (!odn_port_configs_valid(decoded, count, count)) return false;
    memcpy(out, decoded, count * sizeof *out);
    return true;
}
