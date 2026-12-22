#include "starter.h"
#include "input.h"
#include "stm32_rx.h"
#include "sacn_router.h"
#include "artnet_router.h"
#include "artnet_udp.h"
#include "artnet.h"
#include <assert.h>
#include <stdio.h>

struct node_config starter_config = { .name = "TestNode" };
struct odn_port_config starter_port_settings[STARTER_PORT_COUNT];
static odn_rx_frame_fn callback[2]; static void *callback_ctx[2];
static unsigned starts, pauses, resumes, packets; static uint16_t last_universe;
static uint8_t last_channel;
static uint32_t last_destination;
static bool switches[2];
static bool resetting;
static uint32_t clock_ms = 100;
static unsigned sacn_terminations;
static bool network_ready = true, send_ok = true;
bool odn_network_ready(void) { return network_ready; }
bool odn_network_broadcast_address(uint32_t *address) { if (!network_ready) return false; *address = 0x02ffffff; return true; }
static enum starter_lighting_protocol outputs[2];
void desig_get_unique_id(uint32_t *id) { id[0] = 1; id[1] = 2; id[2] = 3; }
void odn_source_identity(const uint32_t id[3], uint8_t cid[16])
{ (void)id; for (unsigned i = 0; i < 16; ++i) cid[i] = 0; cid[6] = 0x50; cid[8] = 0x80; }
u32_t sys_now(void) { return clock_ms; }
bool starter_port_get(unsigned p, enum starter_lighting_protocol *protocol, uint16_t *universe)
{ *protocol = outputs[p]; *universe = 0; return true; }
bool starter_port_configure(unsigned p, enum starter_lighting_protocol protocol, uint16_t universe)
{ (void)universe; outputs[p] = protocol; return true; }
bool starter_switch_active(unsigned p) { return switches[p]; }
bool starter_reset_pending(void) { return resetting; }
void starter_lighting_disable(unsigned p) { (void)p; }
bool starter_artnet_merge_set(unsigned p, enum starter_artnet_merge m) { (void)p; (void)m; return true; }
bool odn_stm32_rx_start(unsigned p, odn_rx_frame_fn fn, void *ctx)
{ callback[p] = fn; callback_ctx[p] = ctx; ++starts; return true; }
void odn_stm32_rx_pause(unsigned p) { assert(p == 0); ++pauses; }
void odn_stm32_rx_resume(unsigned p) { assert(p == 0); ++resumes; }
void odn_stm32_rx_service(unsigned p) { assert(p == 0); }
bool odn_stm32_rx_get_stats(unsigned p, struct odn_stm32_rx_stats *stats)
{ (void)p; *stats = (struct odn_stm32_rx_stats){0}; return true; }
void odn_stm32_rx_stop(unsigned p) { assert(p == 0); }
bool odn_artnet_udp_send(const ip_addr_t *destination, const void *data, uint16_t size)
{
    struct odn_artdmx dmx; assert(destination && odn_artdmx_parse(data, size, &dmx));
    ++packets; last_destination = ip4_addr_get_u32(ip_2_ip4(destination)); last_universe = dmx.port_address; last_channel = dmx.data[0]; return send_ok;
}
bool odn_sacn_udp_send(const ip_addr_t *destination, const void *data, uint16_t size)
{ (void)destination; assert(size > 112); if (((const uint8_t *)data)[112] & 0x40) ++sacn_terminations; return true; }
int main(void)
{
    starter_port_settings[0] = (struct odn_port_config){
        .enabled=true, .direction=ODN_PORT_INPUT, .protocol=ODN_PORT_ARTNET,
        .switch_action=ODN_SWITCH_OUTPUT, .universe=42, .input_destination=0x02010203, .loss_timeout_ms=2500 };
    starter_input_init();
    assert(starts == 1 && starter_input_active(0) && !starter_input_active(1));
    uint8_t levels[512]; assert(!starter_input_snapshot(0, levels));
    uint8_t frame[] = {0, 33, 44}; callback[0](callback_ctx[0], frame, sizeof frame);
    assert(starter_input_snapshot(0, levels) && levels[0] == 33 && levels[1] == 44 && levels[2] == 0);
    uint8_t invalid[] = {1, 99}; callback[0](callback_ctx[0], invalid, sizeof invalid);
    assert(starter_input_snapshot(0, levels) && levels[0] == 33);
    assert(packets == 1 && last_universe == 42 && last_channel == 33);
    struct starter_input_stats stats;
    send_ok = false; network_ready = false; callback[0](callback_ctx[0], frame, sizeof frame);
    network_ready = true; callback[0](callback_ctx[0], frame, sizeof frame); send_ok = true;
    assert(starter_input_get_stats(0, &stats));
    assert(stats.send_failures == 2 && stats.send_failures_offline == 1 && stats.forwarded == 1);
    starter_port_settings[0].universe = 43;
    assert(starter_input_reconfigure(1) && starter_input_reconfigure_pending(0));
    starter_input_service(100);
    assert(!starter_input_reconfigure_pending(0) && starter_input_active(0) && starts == 2);
    callback[0](callback_ctx[0], frame, sizeof frame); assert(last_universe == 43);
    starter_input_set_name("Renamed");
    starter_input_flash_begin(); starter_input_flash_end();
    assert(pauses == 1 && resumes == 1);
    starter_input_service(100);
    switches[0] = true; starter_input_service(101);
    assert(!starter_input_active(0) && outputs[0] == STARTER_PORT_ARTNET);
    switches[0] = false; starter_input_service(102);
    assert(starter_input_active(0) && outputs[0] == STARTER_PORT_DISABLED && starts == 3);
    assert(!starter_input_snapshot(0, levels));
    resetting = true; starter_input_service(103);
    assert(!starter_input_active(0) && outputs[0] == STARTER_PORT_DISABLED);
    /* A changed sACN input must finish all termination packets before the new route starts. */
    resetting = false;
    starter_port_settings[0].protocol = ODN_PORT_SACN;
    starter_port_settings[0].universe = 123;
    assert(starter_input_reconfigure(1)); starter_input_service(clock_ms);
    assert(starter_input_active(0) && !starter_input_reconfigure_pending(0));
    callback[0](callback_ctx[0], frame, sizeof frame);
    starter_port_settings[0].protocol = ODN_PORT_ARTNET;
    starter_port_settings[0].universe = 42;
    assert(starter_input_reconfigure(1)); starter_input_service(clock_ms);
    assert(starter_input_reconfigure_pending(0) && !starter_input_active(0) && sacn_terminations == 1);
    clock_ms = 200; starter_input_service(clock_ms);
    assert(starter_input_reconfigure_pending(0) && sacn_terminations == 2);
    clock_ms = 300; starter_input_service(clock_ms);
    assert(!starter_input_reconfigure_pending(0) && starter_input_active(0) && sacn_terminations == 3);
    callback[0](callback_ctx[0], frame, sizeof frame); assert(last_universe == 42);
    starter_port_settings[0].input_destination = UINT32_MAX;
    assert(starter_input_reconfigure(1)); starter_input_service(clock_ms);
    assert(starter_input_active(0));
    callback[0](callback_ctx[0], frame, sizeof frame);
    ip4_addr_t expected; IP4_ADDR(&expected, 2, 255, 255, 255);
    assert(last_destination == ip4_addr_get_u32(&expected));
    unsigned before = packets; network_ready = false;
    callback[0](callback_ctx[0], frame, sizeof frame);
    assert(packets == before); network_ready = true;
    puts("starter Art-Net input checks passed");
}
