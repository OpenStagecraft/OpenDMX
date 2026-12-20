#ifndef ODN_NETWORK_ADDRESS_H
#define ODN_NETWORK_ADDRESS_H
#include <stdint.h>
/* Packed in network presentation order (first octet in the high byte). */
uint32_t odn_artnet_automatic_address(const uint8_t mac[6], uint16_t oem, uint8_t prefix);
#endif
