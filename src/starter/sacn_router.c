#include "sacn_router.h"
#include "artnet_router.h"
#include "starter.h"
#include "../network/sacn_udp.h"
#include "../protocol/sacn_sources.h"
#include "boards/generic_stm32f107_dual.h"
#include "odn_lighting_defaults.h"
#include <lwip/sys.h>
#include <string.h>

struct port_config { enum starter_lighting_protocol protocol; uint16_t universe; };
static struct port_config ports[BOARD_DMX_PORT_COUNT];
static struct odn_sacn_sources sources[BOARD_DMX_PORT_COUNT], scratch;
static uint8_t rendered[513];
struct cleanup { uint16_t universe; uint8_t refs; };
static struct cleanup cleanups[4];
static uint32_t last_cleanup, last_expiration;
static bool ready;
volatile struct starter_sacn_stats starter_sacn_stats;
bool starter_port_get(unsigned port, enum starter_lighting_protocol *protocol, uint16_t *universe)
{
    if (!ready || port >= BOARD_DMX_PORT_COUNT || !protocol || !universe) return false;
    *protocol = ports[port].protocol;
    *universe = ports[port].universe;
    return true;
}
static void queue_cleanup(uint16_t universe)
{
    for (unsigned i = 0; i < 4; ++i)
        if (cleanups[i].refs && cleanups[i].universe == universe && cleanups[i].refs < UINT8_MAX) {
            ++cleanups[i].refs; return;
        }
    for (unsigned i = 0; i < 4; ++i)
        if (!cleanups[i].refs) { cleanups[i].universe = universe; cleanups[i].refs = 1; return; }
    ++starter_sacn_stats.cleanup_overflows;
}
void starter_sacn_router_service(uint32_t now)
{
    if (ready && (uint32_t)(now - last_expiration) >= 10) {
        last_expiration = now;
        for (unsigned port = 0; port < BOARD_DMX_PORT_COUNT; ++port) {
            if (ports[port].protocol != STARTER_PORT_SACN) continue;
            scratch = sources[port];
            if (!odn_sacn_sources_expire(&scratch, now)) continue;
            size_t length = odn_sacn_sources_render(&scratch, rendered);
            if (length && !starter_lighting_recompute(port, rendered, length)) continue;
            sources[port] = scratch; /* no sources: retain the last output */
        }
    }
    if ((uint32_t)(now - last_cleanup) < 1000) return;
    last_cleanup = now;
    for (unsigned i = 0; i < 4; ++i)
        if (cleanups[i].refs && odn_sacn_leave(cleanups[i].universe)) --cleanups[i].refs;
}
static void on_sacn(void *ctx, const struct odn_sacn_data *data, const ip_addr_t *source, uint16_t source_port)
{
    (void)ctx; (void)source; (void)source_port;
    /* Ignore preview and unsupported synchronization. Termination is handled
     * by source identity; its property values are not sent to output. */
    if ((data->options & 0x80) || (!(data->options & 0x40) &&
        ((data->options & 0x20) || data->synchronization_address || data->value_count < 2 || data->values[0]))) {
        ++starter_sacn_stats.ignored_packets; return;
    }
    bool processed = false;
    for (unsigned port = 0; port < BOARD_DMX_PORT_COUNT; ++port) {
        if (ports[port].protocol != STARTER_PORT_SACN || ports[port].universe != data->universe) continue;
        scratch = sources[port];
        enum odn_sacn_source_result result = odn_sacn_sources_update(&scratch, data, sys_now());
        if (result == ODN_SACN_SOURCE_OLD) { ++starter_sacn_stats.old_sequences; continue; }
        if (result == ODN_SACN_SOURCE_LIMIT) { ++starter_sacn_stats.source_limit; continue; }
        if (result != ODN_SACN_SOURCE_CHANGED) continue;
        size_t length = odn_sacn_sources_render(&scratch, rendered);
        if (length && !(data->options & 0x40 ? starter_lighting_recompute(port, rendered, length) :
                       starter_lighting_update(port, rendered, length))) { ++starter_sacn_stats.rejected_outputs; continue; }
        sources[port] = scratch;
        processed = true;
    }
    if (processed) ++starter_sacn_stats.routed_packets;
    else ++starter_sacn_stats.ignored_packets;
}
bool starter_sacn_router_init(void)
{
    if (ready || starter_artnet_routes()->port_count != BOARD_DMX_PORT_COUNT) return false;
    for (unsigned i = 0; i < BOARD_DMX_PORT_COUNT; ++i) {
        ports[i].protocol = STARTER_PORT_ARTNET;
        ports[i].universe = (uint16_t)i;
    }
    odn_sacn_udp_set_handler(on_sacn, NULL);
    ready = true;
    static const struct port_config defaults[] = {
        {ODN_PORT0_PROTOCOL, ODN_PORT0_UNIVERSE}, {ODN_PORT1_PROTOCOL, ODN_PORT1_UNIVERSE}
    };
    _Static_assert(BOARD_DMX_PORT_COUNT <= sizeof defaults / sizeof defaults[0], "missing port defaults");
    bool ok = true;
    for (unsigned i = 0; i < BOARD_DMX_PORT_COUNT; ++i)
        if (!starter_port_configure(i, defaults[i].protocol, defaults[i].universe)) ok = false;
    return ok;
}
bool starter_port_configure(unsigned port, enum starter_lighting_protocol protocol, uint16_t universe)
{
    if (!ready || port >= BOARD_DMX_PORT_COUNT || (unsigned)protocol > STARTER_PORT_SACN ||
        (protocol == STARTER_PORT_ARTNET && universe > 0x7fff) ||
        (protocol == STARTER_PORT_SACN && (!universe || universe > 63999))) return false;
    struct port_config *p = &ports[port];
    if (p->protocol == protocol && (protocol == STARTER_PORT_DISABLED || p->universe == universe)) return true;
    bool new_group = protocol == STARTER_PORT_SACN;
    if (new_group && !odn_sacn_join(universe)) { ++starter_sacn_stats.membership_errors; return false; }
    if (p->protocol == STARTER_PORT_SACN && !odn_sacn_leave(p->universe)) {
        if (new_group && !odn_sacn_leave(universe)) {
            ++starter_sacn_stats.membership_errors;
            queue_cleanup(universe);
        }
        ++starter_sacn_stats.membership_errors; return false;
    }
    if (protocol == STARTER_PORT_ARTNET) {
        if (!starter_artnet_route_set(port, true, universe)) return false;
    } else if (!starter_artnet_route_set(port, false, 0)) return false;
    if (p->protocol != STARTER_PORT_ARTNET) starter_lighting_disable(port);
    memset(&sources[port], 0, sizeof sources[port]);
    p->protocol = protocol; p->universe = universe;
    return true;
}
