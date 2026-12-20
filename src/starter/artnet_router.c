#include "artnet_router.h"
#include "starter.h"
#include "../network/artnet_udp.h"
#include "../protocol/artnet_sources.h"
#include "boards/generic_stm32f107_dual.h"
#include "odn_lighting_defaults.h"
#include <lwip/sys.h>
#include <string.h>

static struct odn_artnet_routes routes;
struct port_sources {
    struct odn_artnet_sources tracker;
    uint16_t length[ODN_ARTNET_SOURCES];
    uint8_t values[ODN_ARTNET_SOURCES][512];
    uint8_t ltp_values[512], ltp_owner[512];
};
static struct port_sources sources[BOARD_DMX_PORT_COUNT];
static enum starter_artnet_merge merge_mode[BOARD_DMX_PORT_COUNT];
volatile struct starter_artnet_stats starter_artnet_stats;
void starter_artnet_router_service(uint32_t now)
{
    static uint32_t last_service;
    static uint8_t frame[513], owners[512];
    if ((uint32_t)(now - last_service) < 10) return;
    last_service = now;
    for (unsigned port = 0; port < routes.port_count; ++port) {
        if (!routes.ports[port].enabled) continue;
        struct port_sources *p = &sources[port];
        struct odn_artnet_sources candidate = p->tracker;
        bool expired = false;
        size_t length = 0;
        for (unsigned i = 0; i < ODN_ARTNET_SOURCES; ++i) {
            struct odn_artnet_source *s = &candidate.slots[i];
            if (s->active && (int32_t)(now - s->last_ms) >= ODN_ARTNET_SOURCE_TIMEOUT_MS) {
                s->active = false; expired = true;
            }
            if (s->active && p->length[i] > length) length = p->length[i];
        }
        if (!expired) continue;
        if (!length) { p->tracker = candidate; continue; } /* hold last on total loss */
        frame[0] = 0;
        for (size_t channel = 0; channel < length; ++channel) {
            uint8_t value = 0, owner = UINT8_MAX;
            if (merge_mode[port] == STARTER_ARTNET_LTP) {
                owner = p->ltp_owner[channel];
                if (owner < ODN_ARTNET_SOURCES && candidate.slots[owner].active && channel < p->length[owner])
                    value = p->ltp_values[channel];
                else {
                    owner = UINT8_MAX;
                    for (unsigned i = 0; i < ODN_ARTNET_SOURCES; ++i)
                        if (candidate.slots[i].active && channel < p->length[i]) {
                            owner = (uint8_t)i; value = p->values[i][channel]; break;
                        }
                }
                owners[channel] = owner;
            } else {
                for (unsigned i = 0; i < ODN_ARTNET_SOURCES; ++i)
                    if (candidate.slots[i].active && channel < p->length[i] && p->values[i][channel] > value)
                        value = p->values[i][channel];
            }
            frame[channel + 1] = value;
        }
        if (!starter_lighting_recompute(port, frame, length + 1)) continue;
        p->tracker = candidate;
        if (merge_mode[port] == STARTER_ARTNET_LTP) {
            memcpy(p->ltp_values, frame + 1, length);
            memcpy(p->ltp_owner, owners, length);
        }
    }
}
static void on_dmx(void *ctx, const struct odn_artdmx *dmx, const ip_addr_t *source, uint16_t source_port)
{
    (void)ctx; (void)source_port;
    if (!source || !dmx || !dmx->data || dmx->length < 2 || dmx->length > 512) return;
    uint8_t matched = odn_artnet_route_match(&routes, dmx->port_address);
    if (!matched) { ++starter_artnet_stats.unmatched_packets; return; }
    ++starter_artnet_stats.matched_packets;
    uint8_t frame[513] = {0}, new_owner[512];
    uint32_t address = ip4_addr_get_u32(ip_2_ip4(source)), now = sys_now();
    for (unsigned port = 0; port < routes.port_count; ++port) {
        if (!(matched & (1u << port))) continue;
        /* Commit source state only when the frame has been accepted. */
        struct odn_artnet_sources candidate = sources[port].tracker;
        enum odn_artnet_source_result result = odn_artnet_source_observe(&candidate, address, dmx->physical, dmx->sequence, now);
        if (result == ODN_SOURCE_OLD_SEQUENCE) { ++starter_artnet_stats.old_sequences; continue; }
        if (result == ODN_SOURCE_LIMIT) { ++starter_artnet_stats.source_limit; continue; }
        unsigned slot = 0;
        while (slot < ODN_ARTNET_SOURCES &&
               (!candidate.slots[slot].active || candidate.slots[slot].address != address ||
                candidate.slots[slot].physical != dmx->physical)) ++slot;
        if (slot == ODN_ARTNET_SOURCES) { ++starter_artnet_stats.rejected_outputs; continue; }
        const struct odn_artnet_source *old = &sources[port].tracker.slots[slot];
        bool prior = old->active && old->address == address && old->physical == dmx->physical &&
                     (uint32_t)(now - old->last_ms) < ODN_ARTNET_SOURCE_TIMEOUT_MS;
        size_t length = dmx->length;
        for (unsigned i = 0; i < ODN_ARTNET_SOURCES; ++i)
            if (i != slot && candidate.slots[i].active && sources[port].length[i] > length) length = sources[port].length[i];
        for (size_t channel = 0; channel < length; ++channel) {
            uint8_t value = channel < dmx->length ? dmx->data[channel] : 0;
            if (merge_mode[port] == STARTER_ARTNET_HTP) {
                for (unsigned i = 0; i < ODN_ARTNET_SOURCES; ++i)
                    if (i != slot && candidate.slots[i].active && channel < sources[port].length[i] &&
                        sources[port].values[i][channel] > value) value = sources[port].values[i][channel];
            } else {
                uint8_t owner = sources[port].ltp_owner[channel];
                bool changed = channel < dmx->length && (!prior || channel >= sources[port].length[slot] ||
                               sources[port].values[slot][channel] != dmx->data[channel]);
                bool owner_valid = owner < ODN_ARTNET_SOURCES && candidate.slots[owner].active &&
                    (owner == slot ? channel < dmx->length : channel < sources[port].length[owner]);
                if (changed) owner = (uint8_t)slot;
                else if (owner_valid) value = sources[port].ltp_values[channel];
                else {
                    owner = channel < dmx->length ? (uint8_t)slot : UINT8_MAX;
                    for (unsigned i = 0; i < ODN_ARTNET_SOURCES; ++i)
                        if (i != slot && candidate.slots[i].active && channel < sources[port].length[i]) {
                            owner = (uint8_t)i; value = sources[port].values[i][channel]; break;
                        }
                }
                new_owner[channel] = owner;
            }
            frame[channel + 1] = value;
        }
        if (!starter_lighting_update(port, frame, length + 1)) { ++starter_artnet_stats.rejected_outputs; continue; }
        sources[port].tracker = candidate;
        memcpy(sources[port].values[slot], dmx->data, dmx->length);
        sources[port].length[slot] = dmx->length;
        if (merge_mode[port] == STARTER_ARTNET_LTP) {
            memcpy(sources[port].ltp_values, frame + 1, length);
            memcpy(sources[port].ltp_owner, new_owner, length);
        }
    }
}
bool starter_artnet_router_init(void)
{
    if (!odn_artnet_routes_init(&routes, BOARD_DMX_PORT_COUNT)) return false;
    static const unsigned defaults[] = {ODN_PORT0_ARTNET_LTP, ODN_PORT1_ARTNET_LTP};
    _Static_assert(BOARD_DMX_PORT_COUNT <= sizeof defaults / sizeof defaults[0], "missing merge defaults");
    for (unsigned i = 0; i < routes.port_count; ++i) merge_mode[i] = defaults[i] ? STARTER_ARTNET_LTP : STARTER_ARTNET_HTP;
    /* Art-Net Port-Addresses are zero based. These defaults are not persisted. */
    for (unsigned i = 0; i < routes.port_count; ++i)
        if (!odn_artnet_route_set(&routes, i, true, (uint16_t)i)) return false;
    odn_artnet_udp_set_dmx_handler(on_dmx, NULL);
    return true;
}
bool starter_artnet_route_set(unsigned port, bool enabled, uint16_t universe)
{
    if (port >= routes.port_count || universe > 0x7fff) return false;
    if (routes.ports[port].enabled != enabled || routes.ports[port].universe != universe)
        memset(&sources[port], 0, sizeof sources[port]);
    if (routes.ports[port].enabled && (!enabled || routes.ports[port].universe != universe))
        starter_lighting_disable(port);
    return odn_artnet_route_set(&routes, port, enabled, universe);
}
const struct odn_artnet_routes *starter_artnet_routes(void) { return &routes; }
bool starter_artnet_port_merging(unsigned port, uint32_t now)
{
    if (port >= routes.port_count || !routes.ports[port].enabled) return false;
    unsigned active = 0;
    for (unsigned i = 0; i < ODN_ARTNET_SOURCES; ++i) {
        const struct odn_artnet_source *s = &sources[port].tracker.slots[i];
        if (s->active && (uint32_t)(now - s->last_ms) < ODN_ARTNET_SOURCE_TIMEOUT_MS) ++active;
    }
    return active > 1;
}
uint8_t starter_artnet_port_status(unsigned port, uint32_t now)
{
    if (port >= routes.port_count || !routes.ports[port].enabled) return 0;
    return (merge_mode[port] == STARTER_ARTNET_LTP ? 0x02 : 0) |
           (starter_artnet_port_merging(port, now) ? 0x08 : 0);
}
bool starter_artnet_merge_set(unsigned port, enum starter_artnet_merge mode)
{
    if (port >= routes.port_count || (unsigned)mode > STARTER_ARTNET_LTP) return false;
    if (merge_mode[port] == mode) return true;
    starter_lighting_disable(port);
    memset(&sources[port], 0, sizeof sources[port]);
    merge_mode[port] = mode;
    return true;
}
