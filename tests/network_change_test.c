#include "network_change.h"
#include <lwip/netif.h>
#include <assert.h>
#include <stdio.h>
static unsigned applied;
static struct netif *seen;
static ip4_addr_t seen_ip, seen_mask, seen_gateway;
void netif_set_addr(struct netif *n, const ip4_addr_t *ip, const ip4_addr_t *mask, const ip4_addr_t *gateway)
{ ++applied; seen = n; seen_ip = *ip; seen_mask = *mask; seen_gateway = *gateway; }
int main(void)
{
    struct netif n = {0};
    assert(!odn_network_change_schedule(NULL, 0, 0, 0, 0));
    assert(odn_network_change_schedule(&n, 0x0201020b, 0xff000000, 0x02010201, UINT32_MAX - 1000));
    assert(!odn_network_change_schedule(&n, 1, 2, 3, 0));
    odn_network_change_service(498); assert(!applied && odn_network_change_pending());
    odn_network_change_service(499); assert(applied == 1 && seen == &n && !odn_network_change_pending());
    assert(ip4_addr1(&seen_ip) == 2 && ip4_addr2(&seen_ip) == 1 && ip4_addr3(&seen_ip) == 2 && ip4_addr4(&seen_ip) == 11);
    assert(ip4_addr1(&seen_mask) == 255 && ip4_addr4(&seen_mask) == 0 && ip4_addr4(&seen_gateway) == 1);
    odn_network_change_service(500); assert(applied == 1);
    puts("deferred network change checks passed");
}
