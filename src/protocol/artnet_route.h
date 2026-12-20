#ifndef ODN_ARTNET_ROUTE_H
#define ODN_ARTNET_ROUTE_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "artnet.h"

enum { ODN_ROUTE_MAX_PORTS = 4 };
struct odn_artnet_route_port { uint16_t universe; bool enabled; };
struct odn_artnet_routes {
    uint8_t port_count;
    struct odn_artnet_route_port ports[ODN_ROUTE_MAX_PORTS];
};
struct odn_artnet_route_group {
    uint16_t prefix;
    uint8_t count, ports[ODN_ROUTE_MAX_PORTS];
    uint16_t universes[ODN_ROUTE_MAX_PORTS];
};
/* All calls must be serialized by the application. */
bool odn_artnet_routes_init(struct odn_artnet_routes *, unsigned port_count);
bool odn_artnet_route_set(struct odn_artnet_routes *, unsigned port, bool enabled, uint16_t universe);
uint8_t odn_artnet_route_match(const struct odn_artnet_routes *, uint16_t universe);
/* At most four groups; empty output means no Art-Net subscriptions. */
unsigned odn_artnet_route_groups(const struct odn_artnet_routes *, struct odn_artnet_route_group out[ODN_ROUTE_MAX_PORTS]);
typedef bool (*odn_artnet_route_submit_fn)(void *ctx, unsigned port, const uint8_t *frame, size_t length);
/* submit must copy synchronously; frame is borrowed only during the callback.
 * Return a mask of ports that accepted the zero-start-code frame. */
uint8_t odn_artnet_route_dispatch(const struct odn_artnet_routes *, const struct odn_artdmx *, odn_artnet_route_submit_fn, void *ctx);
#endif
