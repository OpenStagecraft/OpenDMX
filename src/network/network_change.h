#ifndef ODN_NETWORK_CHANGE_H
#define ODN_NETWORK_CHANGE_H
#include <stdbool.h>
#include <stdint.h>
struct netif;
/* IPv4 addresses use presentation order (first octet in the high byte).
 * One deferred change at a time lets the HTTP response leave the old address. */
bool odn_network_change_schedule(struct netif *, uint32_t ip, uint32_t mask, uint32_t gateway, uint32_t now_ms);
bool odn_network_change_pending(void);
void odn_network_change_service(uint32_t now_ms);
#endif
