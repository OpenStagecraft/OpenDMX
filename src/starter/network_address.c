#include "network_address.h"
uint32_t odn_artnet_automatic_address(const uint8_t mac[6], uint16_t oem, uint8_t prefix)
{
    uint8_t second = (uint8_t)(mac[3] + (oem >> 8) + (oem & 0xff));
    return (uint32_t)prefix << 24 | (uint32_t)second << 16 | (uint32_t)mac[4] << 8 | mac[5];
}

bool odn_ipv4_broadcast(uint32_t ip, uint32_t mask, uint32_t *broadcast)
{
    uint32_t host = ~mask;
    uint32_t first = ip >> 24;
    if (!broadcast || !mask || host <= 1 || (host & (host + 1)) != 0 ||
        first == 0 || first == 127 || first >= 224 || (ip & host) == 0 || (ip & host) == host)
        return false;
    *broadcast = ip | host;
    return true;
}
