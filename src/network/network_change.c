#include "network_change.h"
#include <lwip/netif.h>
#include <lwip/ip4_addr.h>

enum { NETWORK_CHANGE_DELAY_MS = 1500 };
static struct {
    struct netif *interface;
    ip4_addr_t ip, mask, gateway;
    uint32_t at_ms;
    bool pending;
} change;

bool odn_network_change_schedule(struct netif *interface, uint32_t ip, uint32_t mask, uint32_t gateway, uint32_t now)
{
    if (!interface || change.pending) return false;
    IP4_ADDR(&change.ip, ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
    IP4_ADDR(&change.mask, mask >> 24, (mask >> 16) & 255, (mask >> 8) & 255, mask & 255);
    IP4_ADDR(&change.gateway, gateway >> 24, (gateway >> 16) & 255, (gateway >> 8) & 255, gateway & 255);
    change.interface = interface;
    change.at_ms = now + NETWORK_CHANGE_DELAY_MS;
    change.pending = true;
    return true;
}
bool odn_network_change_pending(void) { return change.pending; }
void odn_network_change_service(uint32_t now)
{
    if (!change.pending || (int32_t)(now - change.at_ms) < 0) return;
    change.pending = false;
    netif_set_addr(change.interface, &change.ip, &change.mask, &change.gateway);
}
