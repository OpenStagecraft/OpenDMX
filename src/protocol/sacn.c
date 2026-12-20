#include "sacn.h"
#include <string.h>
static uint16_t be16(const uint8_t *p) { return (uint16_t)((uint16_t)p[0] << 8 | p[1]); }
static bool pdu(const uint8_t *p, size_t length)
{ return (p[0] & 0xf0) == 0x70 && (((uint16_t)(p[0] & 0x0f) << 8) | p[1]) == length; }
bool odn_sacn_parse(const uint8_t *p, size_t length, struct odn_sacn_data *out)
{
    static const uint8_t identifier[12] = {'A','S','C','-','E','1','.','1','7',0,0,0};
    static const uint8_t root_vector[4] = {0,0,0,4}, frame_vector[4] = {0,0,0,2};
    if (!p || !out || length < 126 || length > 638 || be16(p) != 0x10 || be16(p + 2) != 0 ||
        memcmp(p + 4, identifier, sizeof identifier) || !pdu(p + 16, length - 16) ||
        memcmp(p + 18, root_vector, 4) || !pdu(p + 38, length - 38) ||
        memcmp(p + 40, frame_vector, 4) || !memchr(p + 44, 0, 64) || p[108] > 200 ||
        !pdu(p + 115, length - 115) || p[117] != 0x02 || p[118] != 0xa1 ||
        be16(p + 119) != 0 || be16(p + 121) != 1) return false;
    uint16_t universe = be16(p + 113), sync = be16(p + 109), count = be16(p + 123);
    if (!universe || universe > 63999 || sync > 63999 || !count || count > 513 || length != 125u + count)
        return false;
    const struct odn_sacn_data result = {
        .cid = p + 22, .source_name = p + 44, .values = p + 125,
        .universe = universe, .synchronization_address = sync, .value_count = count,
        .priority = p[108], .sequence = p[111], .options = p[112]
    };
    *out = result;
    return true;
}
