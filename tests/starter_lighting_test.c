#include "starter.h"
#include "stm32_tx.h"
#include <assert.h>
#include <stdio.h>
static enum odn_event_tx_state state[2];
static unsigned init_count[2], reset_count[2], abort_count[2], resume_count[2], sends[2];
static bool paused[2], aborted[2];
static uint32_t clock_ms;
static uint8_t last[2];
static uint8_t starter_scenes[STARTER_PORT_COUNT][513];
static bool scenes_available = true;
const uint8_t *starter_scene_levels(unsigned port)
{ return scenes_available && port < STARTER_PORT_COUNT ? starter_scenes[port] + 1 : NULL; }
static size_t last_size[2];
static uint8_t last_tail[2];
uint32_t sys_now(void) { return clock_ms; }
bool odn_stm32_tx_init(unsigned p) { assert(p < 2); ++init_count[p]; state[p] = EVT_IDLE; return true; }
void odn_stm32_tx_reset(unsigned p) { ++reset_count[p]; state[p] = EVT_GAP; }
bool odn_stm32_tx_submit(unsigned p, const uint8_t *frame, size_t size)
{ assert(size >= 2 && frame[0] == 0); if (state[p] != EVT_IDLE) return false; last[p] = frame[1]; last_size[p] = size; last_tail[p] = frame[size-1]; ++sends[p]; state[p] = EVT_BREAK; return true; }
enum odn_event_tx_state odn_stm32_tx_status(unsigned p) { return state[p]; }
void odn_stm32_tx_pause(unsigned p) { paused[p] = true; if (state[p] == EVT_IDLE) state[p] = EVT_PAUSED; }
void odn_stm32_tx_abort_pause(unsigned p) { ++abort_count[p]; paused[p] = aborted[p] = true; state[p] = EVT_PAUSED; }
void odn_stm32_tx_resume(unsigned p) { ++resume_count[p]; paused[p] = false; if (aborted[p]) { aborted[p] = false; state[p] = EVT_GAP; } else if (state[p] == EVT_PAUSED) state[p] = EVT_IDLE; }
int main(void)
{
    uint8_t frame[] = {0, 1};
    uint8_t levels[512]; assert(!starter_lighting_snapshot(0, levels));
    assert(starter_lighting_format_set(0, 3, 25000));
    assert(!starter_lighting_update(2, frame, sizeof frame));
    starter_lighting_flash_begin();
    assert(!starter_lighting_update(0, frame, sizeof frame) && init_count[0] == 0);
    starter_lighting_flash_end();
    assert(starter_lighting_update(0, frame, sizeof frame));
    assert(init_count[0] == 1 && reset_count[0] == 1 && state[0] == EVT_GAP && init_count[1] == 0);
    assert(starter_lighting_snapshot(0, levels) && levels[0] == 1 && levels[1] == 0);
    starter_lighting_service(0); assert(sends[0] == 0);
    state[0] = EVT_IDLE; starter_lighting_service(2); assert(sends[0] == 1 && last_size[0] == 4 && last_tail[0] == 0);
    assert(!starter_lighting_format_set(0, 0, 25000));
    assert(starter_lighting_update(1, frame, sizeof frame));
    assert(state[1] == EVT_GAP && state[0] == EVT_BREAK);
    state[1] = EVT_IDLE; starter_lighting_service(3); assert(sends[1] == 1);
    starter_lighting_flash_begin();
    assert(abort_count[0] == 1 && abort_count[1] == 1 && paused[0] && paused[1]);
    assert(state[0] == EVT_PAUSED && state[1] == EVT_PAUSED);
    assert(!starter_lighting_update(0, frame, sizeof frame) && !starter_lighting_update(1, frame, sizeof frame));
    starter_lighting_service(40); assert(sends[0] == 1 && sends[1] == 1);
    starter_lighting_flash_end(); assert(!paused[0] && !paused[1] && state[0] == EVT_GAP && state[1] == EVT_GAP);
    state[0] = EVT_IDLE; starter_lighting_service(43); assert(sends[0] == 2 && sends[1] == 1);
    state[1] = EVT_IDLE; starter_lighting_service(44); assert(sends[0] == 2 && sends[1] == 2);
    assert(!starter_lighting_loss_set(2, ODN_PORT_BLACKOUT, 100) && !starter_lighting_loss_set(0, ODN_PORT_BLACKOUT, 99));
    assert(starter_lighting_loss_set(0, ODN_PORT_BLACKOUT, 100));
    clock_ms = 100; frame[1] = 42; assert(starter_lighting_update(0, frame, sizeof frame));
    state[0] = EVT_IDLE; starter_lighting_service(199); assert(last[0] == 42);
    state[0] = EVT_IDLE; starter_lighting_service(200); assert(last[0] == 42);
    starter_lighting_service(224); assert(last[0] == 0);
    frame[1] = 88; assert(starter_lighting_recompute(0, frame, sizeof frame));
    state[0] = EVT_IDLE; starter_lighting_service(249); assert(last[0] == 0);
    clock_ms = 250; frame[1] = 17; assert(starter_lighting_update(0, frame, sizeof frame));
    state[0] = EVT_IDLE; starter_lighting_service(274); assert(last[0] == 17);
    clock_ms = 300; frame[1] = 23; assert(starter_lighting_update(0, frame, sizeof frame));
    state[0] = EVT_IDLE; starter_lighting_service(300); assert(last[0] == 23);
    starter_lighting_flash_begin();
    clock_ms = 450; starter_lighting_service(450); assert(last[0] == 23);
    starter_lighting_flash_end(); state[0] = EVT_IDLE;
    starter_lighting_service(450); assert(last[0] == 0);
    clock_ms = UINT32_MAX - 50; frame[1] = 31; assert(starter_lighting_update(0, frame, sizeof frame));
    state[0] = EVT_IDLE; starter_lighting_service(UINT32_MAX - 50); assert(last[0] == 31);
    state[0] = EVT_IDLE; starter_lighting_service(49); assert(last[0] == 0);
    /* A switch blackout hides new input but retains it for release. */
    clock_ms = 1000; frame[1] = 55; assert(starter_lighting_update(1, frame, sizeof frame));
    state[1] = EVT_IDLE; starter_lighting_service(1000); assert(last[1] == 55);
    starter_lighting_switch_blackout(1, true);
    assert(starter_lighting_snapshot(1, levels) && levels[0] == 55);
    state[1] = EVT_IDLE; starter_lighting_service(1025); assert(last[1] == 0);
    clock_ms = 1026; frame[1] = 77; assert(starter_lighting_update(1, frame, sizeof frame));
    state[1] = EVT_IDLE; starter_lighting_service(1050); assert(last[1] == 0);
    starter_lighting_switch_blackout(1, false);
    state[1] = EVT_IDLE; starter_lighting_service(1075); assert(last[1] == 77);
    /* Signal-loss blackout remains in effect after the switch is released. */
    assert(starter_lighting_loss_set(1, ODN_PORT_BLACKOUT, 100));
    starter_lighting_switch_blackout(1, true);
    state[1] = EVT_IDLE; starter_lighting_service(1126); assert(last[1] == 0);
    starter_lighting_switch_blackout(1, false);
    state[1] = EVT_IDLE; starter_lighting_service(1151); assert(last[1] == 0);
    starter_lighting_disable(1);
    /* Port 1 may now be receiving: a flash pause must not touch its old TX. */
    unsigned aborts_before = abort_count[1], resumes_before = resume_count[1];
    starter_lighting_flash_begin(); starter_lighting_flash_end();
    assert(abort_count[1] == aborts_before && resume_count[1] == resumes_before && paused[1]);
    starter_lighting_switch_blackout(1, true);
    state[1] = EVT_IDLE; starter_lighting_service(1200);
    assert(paused[1]);
    starter_lighting_switch_blackout(1, false);
    /* An absent saved scene is blackout without a RAM-backed default. */
    scenes_available = false; starter_lighting_switch_scene(1, true);
    state[1] = EVT_IDLE; starter_lighting_service(1225); assert(last[1] == 0);
    starter_lighting_switch_scene(1, false); scenes_available = true;
    starter_lighting_switch_test(1, true);
    state[1] = EVT_IDLE; starter_lighting_service(1250); assert(last[1] == 64);
    starter_lighting_switch_test(1, false); assert(paused[1]); /* no source: stop output */
    starter_lighting_switch_test(1, true);
    clock_ms = 1300; frame[1] = 39; assert(starter_lighting_update(1, frame, sizeof frame));
    state[1] = EVT_IDLE; starter_lighting_service(1300); assert(last[1] == 64);
    starter_lighting_switch_test(1, false);
    state[1] = EVT_IDLE; starter_lighting_service(1325); assert(last[1] == 39);
    starter_scenes[1][1] = 123; starter_scenes[1][512] = 88; starter_lighting_switch_scene(1, true);
    starter_scenes[1][1] = 124; starter_lighting_scene_changed(1);
    state[1] = EVT_IDLE; starter_lighting_service(1350); assert(last[1] == 124 && last_size[1] == 513 && last_tail[1] == 88);
    starter_lighting_switch_scene(1, false);
    state[1] = EVT_IDLE; starter_lighting_service(1375); assert(last[1] == 39);
    /* A loss scene is black until edited, respects switches, and yields to live data. */
    assert(starter_lighting_loss_set(1, ODN_PORT_SCENE, 100));
    starter_scenes[1][1] = 0;
    clock_ms = 1400; frame[1] = 21; assert(starter_lighting_update(1, frame, sizeof frame));
    state[1] = EVT_IDLE; starter_lighting_service(1400); assert(last[1] == 21);
    state[1] = EVT_IDLE; starter_lighting_service(1500); assert(last[1] == 0);
    clock_ms = 1501; frame[1] = 22; assert(starter_lighting_update(1, frame, sizeof frame));
    starter_scenes[1][1] = 123;
    state[1] = EVT_IDLE; starter_lighting_service(1525); assert(last[1] == 22);
    state[1] = EVT_IDLE; starter_lighting_service(1601); assert(last[1] == 123);
    starter_lighting_switch_blackout(1, true);
    state[1] = EVT_IDLE; starter_lighting_service(1626); assert(last[1] == 0);
    starter_lighting_switch_blackout(1, false);
    state[1] = EVT_IDLE; starter_lighting_service(1651); assert(last[1] == 123);
    starter_lighting_switch_test(1, true);
    state[1] = EVT_IDLE; starter_lighting_service(1676); assert(last[1] == 64);
    starter_lighting_switch_test(1, false);
    state[1] = EVT_IDLE; starter_lighting_service(1701); assert(last[1] == 123);
    clock_ms = 1702; frame[1] = 89; assert(starter_lighting_update(1, frame, sizeof frame));
    state[1] = EVT_IDLE; starter_lighting_service(1726); assert(last[1] == 89);
    /* A service timestamp sampled just before a fresh frame is not a timeout. */
    clock_ms = 2000; frame[1] = 71; assert(starter_lighting_update(1, frame, sizeof frame));
    state[1] = EVT_IDLE; starter_lighting_service(1999);
    state[1] = EVT_IDLE; starter_lighting_service(2025); assert(last[1] == 71);
    /* Capturing network levels includes channels beyond the configured output size. */
    uint8_t long_frame[] = {0, 4, 5, 6, 7, 8};
    clock_ms = 2100; assert(starter_lighting_update(0, long_frame, sizeof long_frame));
    assert(starter_lighting_snapshot(0, levels) && levels[0] == 4 && levels[4] == 8 && levels[5] == 0);
    /* An initialized output can change its slot count and interval live. */
    assert(starter_lighting_format_set(0, 5, 50000));
    state[0] = EVT_IDLE; starter_lighting_service(2101);
    assert(last_size[0] == 6 && last_tail[0] == 8);
    /* Changing from scene to test with no source must keep the new override running. */
    starter_lighting_disable(1);
    starter_lighting_switch_scene(1, true); starter_lighting_switch_test(1, true);
    starter_lighting_switch_scene(1, false);
    assert(!paused[1]);
    state[1] = EVT_IDLE; starter_lighting_service(2300); assert(last[1] == 64);
    /* The shared transient buffer must not overwrite either port's queued frame. */
    starter_lighting_switch_test(1, false);
    starter_scenes[0][1] = 33; starter_scenes[0][5] = 55;
    starter_scenes[1][1] = 44; starter_scenes[1][512] = 66;
    starter_lighting_switch_scene(0, true);
    starter_lighting_switch_scene(1, true);
    state[0] = state[1] = EVT_IDLE;
    starter_lighting_service(2400);
    assert(last[0] == 33 && last_tail[0] == 55 && last[1] == 44 && last_tail[1] == 66);
    puts("starter lighting checks passed");
}
