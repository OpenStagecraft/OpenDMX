#include "sacn_udp.h"
#include <lwip/igmp.h>
#include <lwip/pbuf.h>
#include <lwip/udp.h>

enum { SACN_PORT = 5568, SACN_MAX_PACKET = 638, SACN_GROUPS = 4 };
struct group { uint16_t universe; uint8_t refs; };
static struct group groups[SACN_GROUPS];
static struct udp_pcb *listener;
static struct netif *interface;
static odn_sacn_handler callback;
static void *callback_ctx;
volatile struct odn_sacn_udp_stats odn_sacn_stats;

bool odn_sacn_udp_send(const ip_addr_t *destination, const void *data, uint16_t length)
{
    if (!listener || !destination || !data || !length || length > SACN_MAX_PACKET) return false;
    struct pbuf *packet = pbuf_alloc(PBUF_TRANSPORT, length, PBUF_RAM);
    if (!packet) return false;
    bool ok = pbuf_take(packet, data, length) == ERR_OK &&
              udp_sendto(listener, packet, destination, SACN_PORT) == ERR_OK;
    pbuf_free(packet);
    return ok;
}

void odn_sacn_udp_set_handler(odn_sacn_handler handler, void *ctx)
{ callback = handler; callback_ctx = ctx; }
static void receive(void *arg, struct udp_pcb *pcb, struct pbuf *p, const ip_addr_t *source, u16_t source_port)
{
    (void)arg; (void)pcb;
    if (!p) return;
    uint8_t bytes[SACN_MAX_PACKET];
    struct odn_sacn_data data;
    if (p->tot_len > sizeof bytes || pbuf_copy_partial(p, bytes, p->tot_len, 0) != p->tot_len ||
        !odn_sacn_parse(bytes, p->tot_len, &data)) ++odn_sacn_stats.rejected;
    else { ++odn_sacn_stats.packets; if (callback) callback(callback_ctx, &data, source, source_port); }
    pbuf_free(p);
}
bool odn_sacn_udp_init(struct netif *netif, odn_sacn_handler handler, void *ctx)
{
    if (!netif || listener) return false;
    struct udp_pcb *pcb = udp_new();
    if (!pcb) { ++odn_sacn_stats.bind_failures; return false; }
    if (udp_bind(pcb, IP_ADDR_ANY, SACN_PORT) != ERR_OK) {
        udp_remove(pcb); ++odn_sacn_stats.bind_failures; return false;
    }
    interface = netif; odn_sacn_udp_set_handler(handler, ctx);
    udp_recv(pcb, receive, NULL); listener = pcb;
    return true;
}
static ip4_addr_t multicast(uint16_t universe)
{
    ip4_addr_t address; IP4_ADDR(&address, 239, 255, universe >> 8, universe & 255);
    return address;
}
bool odn_sacn_join(uint16_t universe)
{
    if (!interface || !universe || universe > 63999) return false;
    for (unsigned i = 0; i < SACN_GROUPS; ++i)
        if (groups[i].refs && groups[i].universe == universe) {
            if (groups[i].refs == UINT8_MAX) return false;
            ++groups[i].refs; return true;
        }
    for (unsigned i = 0; i < SACN_GROUPS; ++i) {
        if (groups[i].refs) continue;
        ip4_addr_t address = multicast(universe);
        if (igmp_joingroup_netif(interface, &address) != ERR_OK) { ++odn_sacn_stats.join_failures; return false; }
        groups[i].universe = universe; groups[i].refs = 1; return true;
    }
    ++odn_sacn_stats.join_failures; return false;
}
bool odn_sacn_leave(uint16_t universe)
{
    if (!interface) return false;
    for (unsigned i = 0; i < SACN_GROUPS; ++i) {
        if (!groups[i].refs || groups[i].universe != universe) continue;
        if (groups[i].refs > 1) { --groups[i].refs; return true; }
        ip4_addr_t address = multicast(universe);
        if (igmp_leavegroup_netif(interface, &address) != ERR_OK) { ++odn_sacn_stats.leave_failures; return false; }
        groups[i].refs = 0; return true;
    }
    return false;
}
