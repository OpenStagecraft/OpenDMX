#include "artnet_discovery.h"
#include "artnet_udp.h"
#include "diagnostics.h"
#include <lwip/dhcp.h>
#include <lwip/sys.h>
#include <string.h>

enum { PENDING_REPLIES = 4 };
struct pending_reply { ip_addr_t address; struct odn_artpoll poll; uint32_t due; bool used; };
static struct pending_reply pending[PENDING_REPLIES];
static struct netif *netif;
static const char *node_name;
static const struct odn_artnet_routes *node_routes;
static uint8_t (*output_status)(unsigned, uint32_t);
static bool (*input_status)(unsigned, uint16_t *, uint8_t *);
static uint16_t reply_count;
static bool broadcast_discovery, poll_started;
static uint32_t last_poll;
static bool broadcast_destination(ip_addr_t *out)
{
    uint32_t ip;
    if (!odn_network_broadcast_address(&ip)) return false;
    IP4_ADDR(out, ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
    return true;
}
void odn_artnet_discovery_set_broadcast(bool enabled)
{
    if (broadcast_discovery != enabled) poll_started = false;
    broadcast_discovery = enabled;
}
volatile struct odn_discovery_stats odn_discovery_stats;

static struct odn_artnet_routes advertised_routes(void)
{
    struct odn_artnet_routes routes = {0};
    if (!node_routes || node_routes->port_count > ODN_ROUTE_MAX_PORTS) return routes;
    routes = *node_routes;
    if (input_status) for (unsigned p = 0; p < routes.port_count; ++p) {
        uint16_t universe; uint8_t status;
        if (input_status(p, &universe, &status)) {
            routes.ports[p].enabled = true;
            routes.ports[p].universe = universe;
        }
    }
    return routes;
}

static void on_poll(void *ctx, const struct odn_artpoll *poll, const ip_addr_t *source, uint16_t source_port)
{
    (void)ctx; (void)source_port;
    if (!netif || !source || ip_addr_isany(source) || ip_addr_ismulticast(source) ||
        ip_addr_isbroadcast(source, netif)) return;
    if (poll->flags & 0x20) {
        bool match = false;
        struct odn_artnet_routes routes = advertised_routes();
        for (unsigned p = 0; p < routes.port_count; ++p)
            if (routes.ports[p].enabled && routes.ports[p].universe >= poll->target_bottom &&
                routes.ports[p].universe <= poll->target_top) { match = true; break; }
        if (!match) return;
    }
    for (unsigned i = 0; i < PENDING_REPLIES; ++i)
        if (pending[i].used && ip_addr_cmp(&pending[i].address, source) &&
            pending[i].poll.flags == poll->flags && pending[i].poll.target_top == poll->target_top &&
            pending[i].poll.target_bottom == poll->target_bottom) return;
    for (unsigned i = 0; i < PENDING_REPLIES; ++i) {
        if (pending[i].used) continue;
        pending[i].address = *source;
        pending[i].poll = *poll;
        pending[i].due = sys_now() + odn_network_random() % 1001u;
        pending[i].used = true;
        ++odn_discovery_stats.queued;
        return;
    }
    ++odn_discovery_stats.dropped;
}
void odn_artnet_discovery_init(struct netif *interface, const char *name, const struct odn_artnet_routes *routes,
                               uint8_t (*port_status)(unsigned, uint32_t), bool (*input_port)(unsigned, uint16_t *, uint8_t *))
{
    netif = interface; node_name = name; node_routes = routes; output_status = port_status; input_status = input_port;
    memset(pending, 0, sizeof pending);
    odn_artnet_udp_set_poll_handler(on_poll, NULL);
}
void odn_artnet_discovery_service(uint32_t now)
{
    if (!netif || ip4_addr_isany_val(*netif_ip4_addr(netif))) return;
    ip_addr_t broadcast;
    bool broadcast_ready = broadcast_discovery && broadcast_destination(&broadcast);
    if (broadcast_ready && (!poll_started || (uint32_t)(now - last_poll) >= 2800)) {
        static const uint8_t poll[] = {'A','r','t','-','N','e','t',0,0,0x20,0,14,0,0};
        if (!odn_artnet_udp_send(&broadcast, poll, sizeof poll)) ++odn_discovery_stats.send_failures;
        last_poll = now;
        poll_started = true;
    }
    for (unsigned i = 0; i < PENDING_REPLIES; ++i) {
        if (!pending[i].used || (int32_t)(now - pending[i].due) < 0) continue;
        struct odn_artnet_advertisement node = {0};
        const ip4_addr_t *ip = netif_ip4_addr(netif);
        node.ip[0] = ip4_addr1(ip); node.ip[1] = ip4_addr2(ip);
        node.ip[2] = ip4_addr3(ip); node.ip[3] = ip4_addr4(ip);
        if (netif->hwaddr_len == 6) memcpy(node.mac, netif->hwaddr, 6);
        node.name = node_name;
        node.dhcp_configured = dhcp_supplied_address(netif) != 0;
        struct odn_artnet_route_group groups[ODN_ROUTE_MAX_PORTS];
        struct odn_artnet_routes routes = advertised_routes();
        unsigned group_count = odn_artnet_route_groups(&routes, groups);
        unsigned replies = group_count ? group_count : 1;
        for (unsigned group = 0; group < replies; ++group) {
            node.output_count = group_count ? groups[group].count : 0;
            node.bind_index = group + 1;
            for (unsigned p = 0; p < node.output_count; ++p) {
                node.universes[p] = groups[group].universes[p];
                uint16_t input_universe; uint8_t input_good = 0;
                node.input[p] = input_status && input_status(groups[group].ports[p], &input_universe, &input_good);
                node.good_input[p] = input_good;
                node.good_output[p] = !node.input[p] && output_status ? output_status(groups[group].ports[p], now) : 0;
            }
            if (!odn_artpoll_matches(&pending[i].poll, &node)) continue;
            node.reply_counter = reply_count;
            uint8_t reply[ODN_ARTPOLL_REPLY_SIZE];
            if (!odn_artpoll_reply_build(reply, sizeof reply, &node)) {
                ++odn_discovery_stats.send_failures;
                continue;
            }
            if (odn_artnet_udp_send(&pending[i].address, reply, sizeof reply))
                ++odn_discovery_stats.sent;
            else ++odn_discovery_stats.send_failures;
            if (broadcast_ready) {
                if (odn_artnet_udp_send(&broadcast, reply, sizeof reply)) ++odn_discovery_stats.sent;
                else ++odn_discovery_stats.send_failures;
            }
            reply_count = (reply_count + 1u) % 10000u;
        }
        pending[i].used = false;
    }
}
