#include "starter.h"
#include "../dmx/output.h"
#include "../dmx/stm32_tx.h"
#include "boards/board.h"
#include "odn_lighting_defaults.h"
#include <string.h>
extern uint32_t sys_now(void);

struct lighting_port {
    struct odn_output output;
    unsigned index;
    uint32_t last_data_ms, loss_timeout_ms, refresh_us;
    uint16_t frame_length, slots;
    uint8_t source_frame[513];
    enum odn_port_loss loss;
    bool initialized, seen_data, loss_latched, switch_blackout, switch_test, switch_scene;
};
static struct lighting_port ports[BOARD_DMX_PORT_COUNT];
static const uint8_t zeros[513] = {0};
/* Lighting calls are serialized in the main context; output_update copies the
 * borrowed frame before returning. No DMA or interrupt retains this buffer. */
static uint8_t transient_frame[513];
static const uint8_t *test_frame(void)
{
    transient_frame[0] = 0;
    memset(transient_frame + 1, 64, 512);
    return transient_frame;
}
static const uint8_t *scene_frame(unsigned port)
{
    const uint8_t *levels = starter_scene_levels(port);
    if (!levels) return zeros;
    transient_frame[0] = 0;
    memcpy(transient_frame + 1, levels, 512);
    return transient_frame;
}
static bool flash_active, defaults_initialized;
static void init_defaults(void)
{
    if (defaults_initialized) return;
    static const uint32_t timeout[] = {ODN_PORT0_LOSS_TIMEOUT_MS, ODN_PORT1_LOSS_TIMEOUT_MS};
    static const bool blackout[] = {ODN_PORT0_BLACKOUT_ON_LOSS, ODN_PORT1_BLACKOUT_ON_LOSS};
    _Static_assert(BOARD_DMX_PORT_COUNT <= sizeof timeout / sizeof timeout[0], "missing loss defaults");
    for (unsigned i = 0; i < BOARD_DMX_PORT_COUNT; ++i) {
        ports[i].loss_timeout_ms = timeout[i]; ports[i].loss = blackout[i] ? ODN_PORT_BLACKOUT : ODN_PORT_HOLD;
        ports[i].slots = 512; ports[i].refresh_us = 25000;
    }
    defaults_initialized = true;
}
static bool submit(void *ctx, const uint8_t *frame, size_t size)
{ return odn_stm32_tx_submit(((struct lighting_port *)ctx)->index, frame, size); }
static void pause_tx(void *ctx) { odn_stm32_tx_pause(((struct lighting_port *)ctx)->index); }
static void resume_tx(void *ctx) { odn_stm32_tx_resume(((struct lighting_port *)ctx)->index); }
static enum odn_event_tx_state status(void *ctx) { return odn_stm32_tx_status(((struct lighting_port *)ctx)->index); }
static const struct odn_output_io io = { submit, pause_tx, resume_tx, status };
static const uint8_t *switch_frame(const struct lighting_port *p)
{ return p->switch_scene ? scene_frame(p->index) : p->switch_test ? test_frame() : NULL; }
static const uint8_t *loss_frame(const struct lighting_port *p)
{ return p->loss == ODN_PORT_SCENE ? scene_frame(p->index) : zeros; }
static bool enable_output(unsigned port)
{
    struct lighting_port *p = &ports[port];
    if (!p->initialized) {
        p->index = port;
        if (!odn_output_init(&p->output, &io, p, p->refresh_us) || !odn_stm32_tx_init(port)) return false;
        odn_stm32_tx_reset(port);
        p->initialized = true;
        odn_output_enable(&p->output, true);
    } else if (!p->output.enabled) {
        odn_stm32_tx_resume(port);
        odn_output_enable(&p->output, true);
    }
    return true;
}

/* Called from the main network context after Ethernet and clocks are ready. */
bool starter_lighting_update(unsigned port, const uint8_t *frame, size_t length)
{
    init_defaults();
    if (port >= BOARD_DMX_PORT_COUNT || flash_active || !frame || length < 2 || length > 513 || !enable_output(port)) return false;
    struct lighting_port *p = &ports[port];
    const size_t output_length = (size_t)p->slots + 1;
    memset(p->source_frame, 0, sizeof p->source_frame);
    memcpy(p->source_frame, frame, length);
    const uint8_t *override = switch_frame(p);
    if (!odn_output_update(&p->output, override ? override : p->switch_blackout ? zeros : p->source_frame,
                           output_length)) return false;
    p->seen_data = true; p->loss_latched = false;
    p->last_data_ms = sys_now(); p->frame_length = (uint16_t)output_length;
    return true;
}
bool starter_lighting_snapshot(unsigned port, uint8_t levels[512])
{
    if (!levels || port >= BOARD_DMX_PORT_COUNT || !ports[port].initialized ||
        !ports[port].output.enabled || !ports[port].seen_data) return false;
    memcpy(levels, ports[port].source_frame + 1, 512);
    return true;
}
bool starter_lighting_loss_set(unsigned port, enum odn_port_loss mode, uint32_t timeout_ms)
{
    init_defaults();
    if (port >= BOARD_DMX_PORT_COUNT || (unsigned)mode > ODN_PORT_SCENE || timeout_ms < 100 || timeout_ms > 86400000) return false;
    struct lighting_port *p = &ports[port];
    p->loss = mode; p->loss_timeout_ms = timeout_ms;
    if (p->loss_latched && p->initialized && p->output.enabled && p->seen_data) {
        if (mode == ODN_PORT_HOLD) p->loss_latched = false;
        const uint8_t *override = switch_frame(p);
        const uint8_t *levels = override ? override : p->switch_blackout ? zeros :
            p->loss_latched ? loss_frame(p) : p->source_frame;
        (void)odn_output_update(&p->output, levels, p->frame_length);
    }
    return true;
}
bool starter_lighting_format_set(unsigned port, uint16_t slots, uint32_t refresh_us)
{
    init_defaults();
    if (port >= BOARD_DMX_PORT_COUNT || slots < 1 || slots > 512 ||
        refresh_us < 25000 || refresh_us > 1000000) return false;
    struct lighting_port *p = &ports[port];
    p->slots = slots; p->refresh_us = refresh_us;
    if (p->initialized) {
        p->output.refresh.interval_us = refresh_us;
        if (p->seen_data) p->frame_length = slots + 1;
        const uint8_t *override = switch_frame(p);
        if (p->output.enabled && (p->seen_data || override)) {
            const uint8_t *levels = override ? override : p->switch_blackout ? zeros :
                p->loss_latched ? loss_frame(p) : p->source_frame;
            (void)odn_output_update(&p->output, levels, (size_t)slots + 1);
        }
    }
    return true;
}
bool starter_lighting_recompute(unsigned port, const uint8_t *frame, size_t length)
{
    if (port >= BOARD_DMX_PORT_COUNT || flash_active || !ports[port].initialized ||
        !ports[port].output.enabled || !frame || length < 2 || length > 513) return false;
    struct lighting_port *p = &ports[port];
    if (p->loss_latched) return true;
    size_t output_length = (size_t)p->slots + 1;
    memset(p->source_frame, 0, sizeof p->source_frame);
    memcpy(p->source_frame, frame, length);
    const uint8_t *override = switch_frame(p);
    if (!odn_output_update(&p->output, override ? override : p->switch_blackout ? zeros : p->source_frame,
                           output_length)) return false;
    p->frame_length = (uint16_t)output_length;
    return true;
}
void starter_lighting_switch_blackout(unsigned port, bool active)
{
    if (port >= BOARD_DMX_PORT_COUNT || flash_active) return;
    struct lighting_port *p = &ports[port];
    if (p->switch_blackout == active) return;
    const uint8_t *override = switch_frame(p);
    if (p->initialized && p->output.enabled && p->seen_data &&
        !odn_output_update(&p->output, override ? override : active ? zeros : p->loss_latched ? loss_frame(p) : p->source_frame,
                           override ? (size_t)p->slots + 1 : p->frame_length)) return;
    p->switch_blackout = active;
}
static void switch_pattern(unsigned port, bool active, bool scene)
{
    init_defaults();
    if (port >= BOARD_DMX_PORT_COUNT || flash_active) return;
    struct lighting_port *p = &ports[port];
    bool *selected = scene ? &p->switch_scene : &p->switch_test;
    if (*selected == active) return;
    if (active) {
        if (!enable_output(port) || !odn_output_update(&p->output, scene ? scene_frame(port) : test_frame(),
                                                       (size_t)p->slots + 1)) return;
        *selected = true;
    } else {
        *selected = false;
        if (!p->initialized || !p->output.enabled) return;
        const uint8_t *override = switch_frame(p);
        if (!p->seen_data && !override) { starter_lighting_disable(port); return; }
        (void)odn_output_update(&p->output, override ? override : p->switch_blackout ? zeros : p->loss_latched ? loss_frame(p) : p->source_frame,
                                override ? (size_t)p->slots + 1 : p->frame_length);
    }
}
void starter_lighting_switch_test(unsigned port, bool active) { switch_pattern(port, active, false); }
void starter_lighting_switch_scene(unsigned port, bool active) { switch_pattern(port, active, true); }
void starter_lighting_scene_changed(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT) return;
    struct lighting_port *p = &ports[port];
    if (!p->initialized || !p->output.enabled) return;
    if (p->switch_scene || (p->loss_latched && p->loss == ODN_PORT_SCENE &&
                            !p->switch_test && !p->switch_blackout))
        (void)odn_output_update(&p->output, scene_frame(port), (size_t)p->slots + 1);
}
void starter_lighting_disable(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].initialized) return;
    odn_output_enable(&ports[port].output, false);
    odn_stm32_tx_abort_pause(port);
    ports[port].seen_data = false; ports[port].loss_latched = false;
}
void starter_lighting_service(uint32_t now_ms)
{
    for (unsigned i = 0; i < BOARD_DMX_PORT_COUNT; ++i) {
        struct lighting_port *p = &ports[i];
        if (!p->initialized) continue;
        if (!flash_active && p->output.enabled && p->seen_data && p->loss != ODN_PORT_HOLD && !p->loss_latched &&
            (int32_t)(now_ms - p->last_data_ms) >= (int32_t)p->loss_timeout_ms) {
            const uint8_t *override = switch_frame(p);
            if (odn_output_update(&p->output, override ? override : p->switch_blackout ? zeros : loss_frame(p),
                                  p->frame_length)) p->loss_latched = true;
        }
        odn_output_service(&p->output, now_ms * 1000u);
    }
}
uint32_t starter_lighting_missed(unsigned port, uint32_t now_ms)
{
    return port < BOARD_DMX_PORT_COUNT && ports[port].initialized ?
        odn_output_missed(&ports[port].output, now_ms * 1000u) : 0;
}
void starter_lighting_flash_begin(void)
{
    flash_active = true;
    for (unsigned i = 0; i < BOARD_DMX_PORT_COUNT; ++i) {
        if (!ports[i].initialized || !ports[i].output.enabled) continue;
        odn_output_quiesce(&ports[i].output);
        odn_stm32_tx_abort_pause(i);
    }
}
void starter_lighting_flash_end(void)
{
    for (unsigned i = 0; i < BOARD_DMX_PORT_COUNT; ++i) {
        if (!ports[i].initialized) continue;
        odn_output_unquiesce(&ports[i].output);
    }
    flash_active = false;
}
