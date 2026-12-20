#include "artnet_route.h"
#include <string.h>

bool odn_artnet_routes_init(struct odn_artnet_routes *r, unsigned port_count)
{
    if (!r || !port_count || port_count > ODN_ROUTE_MAX_PORTS) return false;
    memset(r, 0, sizeof *r);
    r->port_count = (uint8_t)port_count;
    return true;
}
bool odn_artnet_route_set(struct odn_artnet_routes *r, unsigned port, bool enabled, uint16_t universe)
{
    if (!r || port >= r->port_count || r->port_count > ODN_ROUTE_MAX_PORTS || universe > 0x7fff) return false;
    r->ports[port].enabled = enabled;
    r->ports[port].universe = universe;
    return true;
}
uint8_t odn_artnet_route_match(const struct odn_artnet_routes *r, uint16_t universe)
{
    if (!r || r->port_count > ODN_ROUTE_MAX_PORTS || universe > 0x7fff) return 0;
    uint8_t matches = 0;
    for (unsigned i = 0; i < r->port_count; ++i)
        if (r->ports[i].enabled && r->ports[i].universe == universe) matches |= (uint8_t)(1u << i);
    return matches;
}
unsigned odn_artnet_route_groups(const struct odn_artnet_routes *r, struct odn_artnet_route_group out[ODN_ROUTE_MAX_PORTS])
{
    if (!r || !out || r->port_count > ODN_ROUTE_MAX_PORTS) return 0;
    memset(out, 0, sizeof(*out) * ODN_ROUTE_MAX_PORTS);
    unsigned count = 0;
    for (unsigned port = 0; port < r->port_count; ++port) {
        if (!r->ports[port].enabled) continue;
        uint16_t prefix = r->ports[port].universe & 0x7ff0;
        unsigned group = 0;
        while (group < count && out[group].prefix != prefix) ++group;
        if (group == count) out[count++].prefix = prefix;
        unsigned index = out[group].count++;
        out[group].ports[index] = (uint8_t)port;
        out[group].universes[index] = r->ports[port].universe;
    }
    return count;
}
uint8_t odn_artnet_route_dispatch(const struct odn_artnet_routes *r, const struct odn_artdmx *dmx,
                                  odn_artnet_route_submit_fn submit, void *ctx)
{
    if (!dmx || !dmx->data || dmx->length < 2 || dmx->length > 512 || !submit) return 0;
    uint8_t matches = odn_artnet_route_match(r, dmx->port_address);
    if (!matches) return 0;
    uint8_t frame[513] = {0};
    memcpy(frame + 1, dmx->data, dmx->length);
    uint8_t accepted = 0;
    for (unsigned i = 0; i < ODN_ROUTE_MAX_PORTS; ++i)
        if ((matches & (1u << i)) && submit(ctx, i, frame, (size_t)dmx->length + 1))
            accepted |= (uint8_t)(1u << i);
    return accepted;
}
