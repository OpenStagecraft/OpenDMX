#include "input.h"
#include "starter.h"
#include "input_forward.h"
#include "direction.h"
#include "sacn_router.h"
#include "artnet_router.h"
#include "switches.h"
#include "source_identity.h"
#include "../dmx/stm32_rx.h"
#include "../network/artnet_udp.h"
#include "../network/diagnostics.h"
#include "../network/sacn_udp.h"
#include <libopencm3/stm32/desig.h>
#include <lwip/sys.h>
#include <string.h>

static struct odn_input_forward forwarders[STARTER_PORT_COUNT];
static bool active[STARTER_PORT_COUNT];
static bool seen_frame[STARTER_PORT_COUNT];
static uint8_t input_levels[STARTER_PORT_COUNT][512];
static uint32_t last_frame_ms[STARTER_PORT_COUNT];
static uint32_t forwarded[STARTER_PORT_COUNT], send_failures[STARTER_PORT_COUNT], send_failures_offline[STARTER_PORT_COUNT];
static bool initialized, flash_active;
static unsigned reconfigure_mask;
static struct odn_direction directions[STARTER_PORT_COUNT];
static uint8_t input_cid[16];
static bool send_frame(void *ctx, enum odn_input_protocol protocol, uint32_t destination,
                       const uint8_t *packet, size_t length)
{
    unsigned port = (unsigned)(uintptr_t)ctx - 1u;
    ip_addr_t address;
    if (protocol == ODN_INPUT_ARTNET && destination == ODN_ARTNET_BROADCAST_DESTINATION &&
        !odn_network_broadcast_address(&destination)) return false;
    IP4_ADDR(&address, destination >> 24, (destination >> 16) & 255, (destination >> 8) & 255, destination & 255);
    bool sent = protocol == ODN_INPUT_ARTNET ? odn_artnet_udp_send(&address, packet, length) :
                                               odn_sacn_udp_send(&address, packet, length);
    if (port < STARTER_PORT_COUNT) {
        if (sent) ++forwarded[port];
        else { ++send_failures[port]; if (!odn_network_ready()) ++send_failures_offline[port]; }
    }
    return sent;
}
static void received(void *ctx, const uint8_t *frame, size_t length)
{
    unsigned port = (unsigned)(uintptr_t)ctx;
    if (port < STARTER_PORT_COUNT && active[port] && frame && length >= 2 && length <= 513 && frame[0] == 0) {
        memset(input_levels[port], 0, sizeof input_levels[port]);
        memcpy(input_levels[port], frame + 1, length - 1);
        seen_frame[port] = true; last_frame_ms[port] = sys_now();
        (void)odn_input_forward_frame(&forwarders[port], frame, length, sys_now());
    }
}
static bool stop_direction(void *ctx, enum odn_direction_mode mode)
{
    unsigned i = (unsigned)(uintptr_t)ctx;
    if (mode == ODN_DIRECTION_INPUT) {
        odn_stm32_rx_stop(i);
        active[i] = false;
        if (!forwarders[i].send) return true;
        return odn_input_forward_stop(&forwarders[i], sys_now());
    }
    if (mode == ODN_DIRECTION_OUTPUT) {
        if (!starter_port_configure(i, STARTER_PORT_DISABLED, 0)) return false;
        starter_lighting_disable(i);
    }
    return true;
}
static bool start_direction(void *ctx, enum odn_direction_mode mode)
{
    unsigned i = (unsigned)(uintptr_t)ctx;
    const struct odn_port_config *p = &starter_port_settings[i];
    if (mode == ODN_DIRECTION_INPUT) {
        enum starter_lighting_protocol output_protocol;
        uint16_t output_universe;
        if (!starter_port_get(i, &output_protocol, &output_universe) ||
            output_protocol != STARTER_PORT_DISABLED) return false;
        enum odn_input_protocol protocol = p->protocol == ODN_PORT_SACN ? ODN_INPUT_SACN : ODN_INPUT_ARTNET;
        uint32_t destination = p->input_destination;
        if (protocol == ODN_INPUT_SACN && !destination) destination = UINT32_C(0xefff0000) | p->universe;
        if (!odn_input_forward_init(&forwarders[i], protocol, p->universe,
                                    destination, p->loss_timeout_ms, input_cid,
                                    starter_config.name, send_frame, (void *)(uintptr_t)(i + 1))) return false;
        seen_frame[i] = false;
        active[i] = odn_stm32_rx_start(i, received, (void *)(uintptr_t)i);
        return active[i];
    }
    if (mode == ODN_DIRECTION_OUTPUT) {
        enum starter_lighting_protocol protocol = p->protocol == ODN_PORT_SACN ? STARTER_PORT_SACN : STARTER_PORT_ARTNET;
        if (!starter_artnet_merge_set(i, p->merge == ODN_PORT_LTP ? STARTER_ARTNET_LTP : STARTER_ARTNET_HTP)) return false;
        return starter_port_configure(i, protocol, p->universe);
    }
    return false;
}
static const struct odn_direction_io direction_io = {stop_direction, start_direction};
void starter_input_init(void)
{
    uint32_t unique_id[3];
    desig_get_unique_id(unique_id);
    odn_source_identity(unique_id, input_cid);
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) {
        enum starter_lighting_protocol protocol;
        uint16_t universe;
        if (!starter_port_get(i, &protocol, &universe) || protocol != STARTER_PORT_DISABLED ||
            !odn_direction_init(&directions[i], &direction_io, (void *)(uintptr_t)i)) return;
    }
    initialized = true;
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) {
        enum odn_direction_mode mode = odn_direction_requested(&starter_port_settings[i], starter_switch_active(i));
        (void)odn_direction_apply(&directions[i], mode);
    }
}
void starter_input_service(uint32_t now)
{
    (void)now;
    if (!initialized || flash_active) return;
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) {
        enum odn_direction_mode mode = starter_reset_pending() ? ODN_DIRECTION_DISABLED :
            odn_direction_requested(&starter_port_settings[i], starter_switch_active(i));
        if (reconfigure_mask & (1u << i)) {
            /* Finish old sACN termination and quiesce the old physical mode
             * before starting the newly configured route. Retry failures. */
            if (!odn_direction_apply(&directions[i], ODN_DIRECTION_DISABLED) ||
                !odn_direction_apply(&directions[i], mode)) continue;
            reconfigure_mask &= ~(1u << i);
        } else {
            (void)odn_direction_apply(&directions[i], mode);
        }
        if (active[i]) {
            odn_stm32_rx_service(i);
            /* RX callbacks timestamp frames while service drains the queue. */
            odn_input_forward_service(&forwarders[i], sys_now());
        }
    }
}
void starter_input_set_name(const char *name)
{
    if (!name) return;
    size_t length = strlen(name);
    if (length >= sizeof forwarders[0].name) return;
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) {
        if (!active[i]) continue;
        memset(forwarders[i].name, 0, sizeof forwarders[i].name);
        memcpy(forwarders[i].name, name, length);
    }
}
bool starter_input_reconfigure(unsigned mask)
{
    if (!initialized || (mask & ~((1u << STARTER_PORT_COUNT) - 1u))) return false;
    reconfigure_mask |= mask;
    return true;
}
bool starter_input_reconfigure_pending(unsigned port)
{ return port < STARTER_PORT_COUNT && (reconfigure_mask & (1u << port)) != 0; }
void starter_input_set_timeout(unsigned port, uint32_t timeout_ms)
{
    if (port < STARTER_PORT_COUNT && active[port]) forwarders[port].timeout_ms = timeout_ms;
}
bool starter_input_active(unsigned port)
{ return port < STARTER_PORT_COUNT && active[port]; }
bool starter_input_artnet(unsigned port, uint16_t *universe, uint8_t *status)
{
    if (!universe || !status || !starter_input_active(port) || starter_port_settings[port].protocol != ODN_PORT_ARTNET) return false;
    *universe = starter_port_settings[port].universe;
    *status = seen_frame[port] && (uint32_t)(sys_now() - last_frame_ms[port]) < starter_port_settings[port].loss_timeout_ms ? 0x80 : 0;
    return true;
}
bool starter_input_get_stats(unsigned port, struct starter_input_stats *stats)
{
    struct odn_stm32_rx_stats rx;
    if (!stats || !starter_input_active(port) || !odn_stm32_rx_get_stats(port, &rx)) return false;
    *stats = (struct starter_input_stats){ rx.frames, rx.invalid_frames, rx.uart_errors,
        rx.overflows + rx.queue_overflows, forwarded[port], send_failures[port], send_failures_offline[port] };
    return true;
}
bool starter_input_snapshot(unsigned port, uint8_t levels[512])
{
    if (!levels || !starter_input_active(port) || !seen_frame[port]) return false;
    memcpy(levels, input_levels[port], 512);
    return true;
}
void starter_input_flash_begin(void)
{ flash_active = true; for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) if (active[i]) odn_stm32_rx_pause(i); }
void starter_input_flash_end(void)
{ for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) if (active[i]) odn_stm32_rx_resume(i); flash_active = false; }
