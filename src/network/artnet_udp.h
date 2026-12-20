#ifndef ODN_ARTNET_UDP_H
#define ODN_ARTNET_UDP_H
#include <stdbool.h>
#include <stdint.h>
#include <lwip/ip_addr.h>
#include "../protocol/artnet.h"

struct odn_artnet_udp_handlers {
    /* Frame data and source are borrowed and valid only during the callback. */
    void (*dmx)(void *ctx, const struct odn_artdmx *, const ip_addr_t *, uint16_t source_port);
    void (*poll)(void *ctx, const struct odn_artpoll *, const ip_addr_t *, uint16_t source_port);
    void *ctx;
};
typedef void (*odn_artnet_dmx_handler)(void *, const struct odn_artdmx *, const ip_addr_t *, uint16_t);
typedef void (*odn_artnet_poll_handler)(void *, const struct odn_artpoll *, const ip_addr_t *, uint16_t);
struct odn_artnet_udp_stats {
    uint32_t dmx_packets, poll_packets, rejected_packets, bind_failures;
};
extern volatile struct odn_artnet_udp_stats odn_artnet_stats;
/* Calls, handlers and lwIP delivery run in the same NO_SYS main context. */
bool odn_artnet_udp_init(const struct odn_artnet_udp_handlers *handlers);
void odn_artnet_udp_set_handlers(const struct odn_artnet_udp_handlers *handlers);
void odn_artnet_udp_set_dmx_handler(odn_artnet_dmx_handler handler, void *ctx);
void odn_artnet_udp_set_poll_handler(odn_artnet_poll_handler handler, void *ctx);
bool odn_artnet_udp_send(const ip_addr_t *destination, const void *data, uint16_t length);
#endif
