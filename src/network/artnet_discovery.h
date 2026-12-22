#ifndef ODN_ARTNET_DISCOVERY_H
#define ODN_ARTNET_DISCOVERY_H
#include <stdint.h>
#include <stdbool.h>
#include <lwip/netif.h>
#include "../protocol/artnet_route.h"

struct odn_discovery_stats { uint32_t queued, sent, dropped, send_failures; };
extern volatile struct odn_discovery_stats odn_discovery_stats;
/* Call after the Art-Net listener is initialized. */
void odn_artnet_discovery_init(struct netif *interface, const char *name, const struct odn_artnet_routes *routes,
                               uint8_t (*port_status)(unsigned port, uint32_t now_ms),
                               bool (*input_port)(unsigned port, uint16_t *universe, uint8_t *status));
/* Optional legacy discovery sends periodic subnet ArtPoll and broadcast copies of replies. */
void odn_artnet_discovery_set_broadcast(bool enabled);
void odn_artnet_discovery_service(uint32_t now_ms);
#endif
