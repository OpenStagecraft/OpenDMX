#include "artnet_discovery.h"
#include "artnet_udp.h"
#include <lwip/dhcp.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static struct odn_artnet_udp_handlers handlers;
static uint32_t clock_ms, random_value;
static unsigned sends, polls, broadcast_replies;
static bool broadcast_ready = true;
bool odn_network_broadcast_address(uint32_t *ip) { if (!broadcast_ready) return false; *ip = 0xc0a801ff; return true; }
static bool send_error;
static bool input_enabled;
static uint8_t reply[ODN_ARTPOLL_REPLY_SIZE];
static uint8_t bind_indices[16], net_fields[16], merge_fields[16];
static ip_addr_t destination;
void odn_artnet_udp_set_poll_handler(odn_artnet_poll_handler fn, void *ctx) { handlers.poll = fn; handlers.ctx = ctx; }
bool odn_artnet_udp_send(const ip_addr_t *dst, const void *data, uint16_t len)
{
    destination = *dst;
    if (len == 14) {
        assert(!memcmp(data, "Art-Net\0\0\x20\0\x0e", 12)); ++polls;
        assert(ip4_addr4(ip_2_ip4(dst)) == 255); return !send_error;
    }
    assert(len == sizeof reply && sends < 16);
    if (ip4_addr4(ip_2_ip4(dst)) == 255) ++broadcast_replies;
    memcpy(reply, data, len); bind_indices[sends] = reply[211]; net_fields[sends] = reply[18]; merge_fields[sends] = reply[182]; ++sends; return !send_error;
}
u32_t sys_now(void) { return clock_ms; }
uint32_t odn_network_random(void) { return random_value; }
u8_t dhcp_supplied_address(const struct netif *n) { (void)n; return 1; }
u8_t ip4_addr_isbroadcast_u32(u32_t addr, const struct netif *n) { (void)n; return addr == 0xffffffffu; }
static uint8_t status(unsigned port, uint32_t now) { (void)now; return port == 0 ? 0x08 : 0; }
static bool input_port(unsigned port, uint16_t *universe, uint8_t *status)
{ if (port || !input_enabled) return false; *universe = 0x1234; *status = 0x80; return true; }
int main(void)
{
    struct netif n = {0}; n.hwaddr_len = 6;
    uint8_t mac[6] = {2,1,2,3,4,5}; memcpy(n.hwaddr, mac, 6);
    IP4_ADDR(&n.ip_addr, 192,168,1,2);
    ip_addr_t controller; IP4_ADDR(&controller, 192,168,1,10);
    struct odn_artpoll poll = {0};
    struct odn_artnet_routes routes;
    assert(odn_artnet_routes_init(&routes, 2));
    odn_artnet_discovery_init(&n, "Node", &routes, status, input_port);
    assert(handlers.poll);
    poll.flags = 0x20; handlers.poll(handlers.ctx, &poll, &controller, 6454);
    assert(odn_discovery_stats.queued == 0); /* no subscriptions */
    poll.flags = 0; clock_ms = 100; random_value = 250;
    handlers.poll(handlers.ctx, &poll, &controller, 6454);
    handlers.poll(handlers.ctx, &poll, &controller, 6454);
    assert(odn_discovery_stats.queued == 1);
    odn_artnet_discovery_service(349); assert(sends == 0);
    odn_artnet_discovery_service(350); assert(sends == 1 && odn_discovery_stats.sent == 1);
    assert(ip_addr_cmp(&destination, &controller));
    assert(reply[10] == 192 && reply[11] == 168 && reply[12] == 1 && reply[13] == 2);
    assert(!memcmp(reply + 201, mac, 6) && reply[173] == 0 && reply[212] == 0x0f);
    clock_ms = 0xfffffff0u; random_value = 30;
    handlers.poll(handlers.ctx, &poll, &controller, 6454);
    odn_artnet_discovery_service(13); assert(sends == 1);
    send_error = true; odn_artnet_discovery_service(14);
    assert(sends == 2 && odn_discovery_stats.send_failures == 1);
    send_error = false; random_value = 0; clock_ms = 1000;
    IP4_ADDR(&n.ip_addr, 0,0,0,0);
    for (unsigned i = 0; i < 5; ++i) {
        IP4_ADDR(&controller, 192,168,1,20 + i);
        handlers.poll(handlers.ctx, &poll, &controller, 6454);
    }
    assert(odn_discovery_stats.queued == 6 && odn_discovery_stats.dropped == 1);
    odn_artnet_discovery_service(1000); assert(sends == 2);
    IP4_ADDR(&n.ip_addr, 192,168,1,2);
    odn_artnet_discovery_service(1001);
    assert(sends == 6 && odn_discovery_stats.sent == 5);
    assert(odn_artnet_route_set(&routes, 0, true, 0x1234));
    assert(odn_artnet_route_set(&routes, 1, true, 0x2345));
    clock_ms = 2000; IP4_ADDR(&controller, 192,168,1,10);
    poll.flags = 0x20; poll.target_bottom = poll.target_top = 0x2345;
    handlers.poll(handlers.ctx, &poll, &controller, 6454);
    odn_artnet_discovery_service(2000);
    assert(sends == 7 && bind_indices[6] == 2 && net_fields[6] == 0x23 && reply[173] == 1 && reply[190] == 5);
    poll.flags = 0; handlers.poll(handlers.ctx, &poll, &controller, 6454);
    odn_artnet_discovery_service(2000);
    assert(sends == 9 && bind_indices[7] == 1 && bind_indices[8] == 2 && merge_fields[7] == 8 && merge_fields[8] == 0);
    input_enabled = true; poll.flags = 0x20; poll.target_bottom = poll.target_top = 0x1234;
    handlers.poll(handlers.ctx, &poll, &controller, 6454); odn_artnet_discovery_service(2000);
    assert(sends == 10 && reply[174] == 0x40 && reply[178] == 0x80 && reply[186] == 4 && reply[190] == 0);
    /* Optional legacy mode polls the current subnet and sends unicast and broadcast copies. */
    odn_artnet_discovery_set_broadcast(true);
    odn_artnet_discovery_service(2001); assert(polls == 1);
    odn_artnet_discovery_service(4800); assert(polls == 1);
    odn_artnet_discovery_service(4801); assert(polls == 2);
    broadcast_ready = false; odn_artnet_discovery_service(8000); assert(polls == 2);
    broadcast_ready = true; odn_artnet_discovery_service(8001); assert(polls == 3);
    clock_ms = 8002; poll.flags = 0;
    handlers.poll(handlers.ctx, &poll, &controller, 6454); odn_artnet_discovery_service(8002);
    assert(sends == 14 && broadcast_replies == 2);
    odn_artnet_discovery_set_broadcast(false);
    odn_artnet_discovery_service(12000); assert(polls == 3);
    clock_ms = 12000; handlers.poll(handlers.ctx, &poll, &controller, 6454);
    odn_artnet_discovery_service(12000); assert(sends == 16 && broadcast_replies == 2);
    puts("Art-Net discovery checks passed");
}
