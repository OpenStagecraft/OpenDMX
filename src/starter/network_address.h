#ifndef ODN_NETWORK_ADDRESS_H
#define ODN_NETWORK_ADDRESS_H
#include <stdint.h>
#include <stdbool.h>
/* Packed in network presentation order (first octet in the high byte). */
uint32_t odn_artnet_automatic_address(const uint8_t mac[6], uint16_t oem, uint8_t prefix);
/* Return a directed broadcast for a configured IPv4 subnet with host space. */
bool odn_ipv4_broadcast(uint32_t ip, uint32_t mask, uint32_t *broadcast);
#endif
