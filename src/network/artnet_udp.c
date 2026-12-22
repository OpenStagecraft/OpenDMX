#include "artnet_udp.h"
#include <string.h>
#include <lwip/pbuf.h>
#include <lwip/udp.h>

enum { ARTNET_PORT = 6454, MAX_PACKET_PREFIX = 18 + 512 };
volatile struct odn_artnet_udp_stats odn_artnet_stats;
static struct udp_pcb *listener;
static struct odn_artnet_udp_handlers callbacks;
static void *dmx_context, *poll_context;

bool odn_artnet_udp_send(const ip_addr_t *destination, const void *data, uint16_t length)
{
    if (!listener || !destination || !data || !length) return false;
    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, length, PBUF_RAM);
    if (!p) return false;
    bool ok = pbuf_take(p, data, length) == ERR_OK && udp_sendto(listener, p, destination, ARTNET_PORT) == ERR_OK;
    pbuf_free(p);
    return ok;
}

void odn_artnet_udp_set_handlers(const struct odn_artnet_udp_handlers *handlers)
{
    if (handlers) { callbacks = *handlers; dmx_context = poll_context = handlers->ctx; }
    else { memset(&callbacks, 0, sizeof callbacks); dmx_context = poll_context = NULL; }
}
void odn_artnet_udp_set_dmx_handler(odn_artnet_dmx_handler handler, void *ctx)
{ callbacks.dmx = handler; dmx_context = ctx; }
void odn_artnet_udp_set_poll_handler(odn_artnet_poll_handler handler, void *ctx)
{ callbacks.poll = handler; poll_context = ctx; }
static void receive(void *arg, struct udp_pcb *pcb, struct pbuf *packet,
                    const ip_addr_t *source, u16_t source_port)
{
    (void)arg; (void)pcb;
    if (!packet) return;
    uint8_t data[MAX_PACKET_PREFIX];
    u16_t size = packet->tot_len < sizeof data ? packet->tot_len : sizeof data;
    if (pbuf_copy_partial(packet, data, size, 0) != size) {
        ++odn_artnet_stats.rejected_packets;
    } else {
        struct odn_artdmx dmx;
        struct odn_artpoll poll;
        if (odn_artdmx_parse(data, size, &dmx)) {
            ++odn_artnet_stats.dmx_packets;
            if (callbacks.dmx) callbacks.dmx(dmx_context, &dmx, source, source_port);
        } else if (odn_artpoll_parse(data, size, &poll)) {
            ++odn_artnet_stats.poll_packets;
            if (callbacks.poll) callbacks.poll(poll_context, &poll, source, source_port);
        } else if (size >= 207 && !memcmp(data, "Art-Net\0", 8) && data[8] == 0 && data[9] == 0x21) {
            /* Discovery replies are valid but subscriber discovery is not implemented. */
        } else ++odn_artnet_stats.rejected_packets;
    }
    pbuf_free(packet);
}
bool odn_artnet_udp_init(const struct odn_artnet_udp_handlers *handlers)
{
    if (listener) return false;
    struct udp_pcb *pcb = udp_new();
    if (!pcb) { ++odn_artnet_stats.bind_failures; return false; }
    ip_set_option(pcb, SOF_BROADCAST);
    if (udp_bind(pcb, IP_ADDR_ANY, ARTNET_PORT) != ERR_OK) {
        udp_remove(pcb);
        ++odn_artnet_stats.bind_failures;
        return false;
    }
    odn_artnet_udp_set_handlers(handlers);
    udp_recv(pcb, receive, NULL);
    listener = pcb;
    return true;
}
