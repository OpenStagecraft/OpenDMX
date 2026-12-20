#include "network_address.h"
uint32_t odn_artnet_automatic_address(const uint8_t mac[6], uint16_t oem, uint8_t prefix)
{
    uint8_t second = (uint8_t)(mac[3] + (oem >> 8) + (oem & 0xff));
    return (uint32_t)prefix << 24 | (uint32_t)second << 16 | (uint32_t)mac[4] << 8 | mac[5];
}
