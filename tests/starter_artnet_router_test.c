#include "artnet_router.h"
#include "artnet_udp.h"
#include "starter.h"
#include <assert.h>
#include <stdio.h>
static odn_artnet_dmx_handler handler;
static void *handler_ctx;
static uint8_t frame_data[2][513];
static size_t frame_length[2];
static unsigned updates[2], disables[2];
static bool fail_port1;
static uint32_t clock_ms;
u32_t sys_now(void) { return clock_ms; }
void odn_artnet_udp_set_dmx_handler(odn_artnet_dmx_handler fn, void *ctx) { handler = fn; handler_ctx = ctx; }
bool starter_lighting_update(unsigned port, const uint8_t *frame, size_t length)
{
    assert(port < 2 && length <= 513);
    if (port == 1 && fail_port1) return false;
    for (size_t i = 0; i < length; ++i) frame_data[port][i] = frame[i];
    frame_length[port] = length; ++updates[port]; return true;
}
void starter_lighting_disable(unsigned port) { assert(port < 2); ++disables[port]; }
bool starter_lighting_recompute(unsigned port, const uint8_t *frame, size_t length)
{ return starter_lighting_update(port, frame, length); }
int main(void)
{
    assert(starter_artnet_router_init() && handler);
    ip_addr_t source = {0};
    uint8_t data[2] = {42, 99};
    struct odn_artdmx frame = {.port_address = 0, .length = 2, .data = data};
    handler(handler_ctx, &frame, &source, 6454);
    assert(updates[0] == 1 && updates[1] == 0 && frame_length[0] == 3);
    assert(frame_data[0][0] == 0 && frame_data[0][1] == 42 && frame_data[0][2] == 99);
    frame.port_address = 1; handler(handler_ctx, &frame, &source, 6454);
    assert(updates[1] == 1);
    assert(starter_artnet_route_set(1, true, 0) && disables[1] == 1);
    fail_port1 = true; frame.port_address = 0; handler(handler_ctx, &frame, &source, 6454);
    assert(updates[0] == 2 && updates[1] == 1 && starter_artnet_stats.rejected_outputs == 1);
    assert(starter_artnet_route_set(0, false, 0) && disables[0] == 1);
    frame.port_address = 5; handler(handler_ctx, &frame, &source, 6454);
    assert(starter_artnet_stats.unmatched_packets == 1);
    frame.port_address = 0; frame.sequence = 42; fail_port1 = false;
    handler(handler_ctx, &frame, &source, 6454); assert(updates[1] == 2);
    handler(handler_ctx, &frame, &source, 6454); assert(updates[1] == 2 && starter_artnet_stats.old_sequences == 1);
    frame.sequence = 41; handler(handler_ctx, &frame, &source, 6454); assert(updates[1] == 2);
    frame.sequence = 43; handler(handler_ctx, &frame, &source, 6454); assert(updates[1] == 3);
    ip_addr_t other = {0}; IP4_ADDR(&other, 10,0,0,1);
    uint8_t other_data[] = {100,20,250};
    struct odn_artdmx second = {.port_address = 0, .length = 3, .data = other_data, .sequence = 1};
    handler(handler_ctx, &second, &other, 6454);
    assert(updates[1] == 4 && frame_length[1] == 4 && frame_data[1][1] == 100 &&
           frame_data[1][2] == 99 && frame_data[1][3] == 250);
    assert(starter_artnet_port_merging(1, 0));
    ip_addr_t third = {0}; IP4_ADDR(&third, 10,0,0,2);
    handler(handler_ctx, &second, &third, 6454);
    assert(updates[1] == 4 && starter_artnet_stats.source_limit == 1);
    clock_ms = 10000; second.sequence = 2;
    handler(handler_ctx, &second, &other, 6454);
    assert(updates[1] == 5 && frame_data[1][2] == 20 && !starter_artnet_port_merging(1, clock_ms));
    fail_port1 = true; second.sequence = 3;
    handler(handler_ctx, &second, &other, 6454); assert(updates[1] == 5);
    fail_port1 = false; handler(handler_ctx, &second, &other, 6454);
    assert(updates[1] == 6); /* failed output did not commit the sequence */
    assert(starter_artnet_merge_set(1, STARTER_ARTNET_LTP));
    assert(starter_artnet_port_status(1, clock_ms) == 0x02);
    uint8_t a_values[] = {10,50}, b_values[] = {20,40,30};
    struct odn_artdmx a = {.port_address = 0, .length = 2, .data = a_values};
    struct odn_artdmx b = {.port_address = 0, .length = 3, .data = b_values};
    handler(handler_ctx, &a, &source, 6454);
    handler(handler_ctx, &b, &other, 6454);
    assert(frame_data[1][1] == 20 && frame_data[1][2] == 40 && frame_data[1][3] == 30);
    handler(handler_ctx, &a, &source, 6454); /* unchanged input must not steal slots */
    assert(frame_data[1][1] == 20 && frame_data[1][2] == 40);
    a_values[0] = 15; handler(handler_ctx, &a, &source, 6454);
    handler(handler_ctx, &b, &other, 6454);
    assert(frame_data[1][1] == 15 && frame_data[1][2] == 40 && frame_data[1][3] == 30);
    b_values[1] = 41; handler(handler_ctx, &b, &other, 6454);
    assert(frame_data[1][1] == 15 && frame_data[1][2] == 41 && starter_artnet_port_status(1, clock_ms) == 0x0a);
    fail_port1 = true; b_values[0] = 200; handler(handler_ctx, &b, &other, 6454);
    fail_port1 = false; handler(handler_ctx, &a, &source, 6454);
    assert(frame_data[1][1] == 15); /* rejected update did not commit ownership */
    handler(handler_ctx, &b, &other, 6454); assert(frame_data[1][1] == 200);
    b_values[0] = 20; handler(handler_ctx, &b, &other, 6454);
    a_values[0] = 16; handler(handler_ctx, &a, &source, 6454);
    clock_ms = 19999; handler(handler_ctx, &b, &other, 6454);
    assert(frame_data[1][1] == 16);
    clock_ms = 20000; handler(handler_ctx, &b, &other, 6454);
    assert(frame_data[1][1] == 20 && frame_data[1][2] == 41 && !starter_artnet_port_merging(1, clock_ms));
    assert(starter_artnet_merge_set(1, STARTER_ARTNET_HTP));
    a_values[0] = 90; a_values[1] = 10; b_values[0] = 10; b_values[1] = 90;
    clock_ms = 30000; handler(handler_ctx, &a, &source, 6454);
    clock_ms = 35000; handler(handler_ctx, &b, &other, 6454);
    assert(frame_data[1][1] == 90 && frame_data[1][2] == 90);
    unsigned before = updates[1];
    fail_port1 = true; starter_artnet_router_service(40000);
    assert(updates[1] == before); /* retry expiration after a failed recompute */
    fail_port1 = false; starter_artnet_router_service(40010);
    assert(updates[1] == before + 1 && frame_data[1][1] == 10 && frame_data[1][2] == 90);
    before = updates[1]; starter_artnet_router_service(45000);
    assert(updates[1] == before); /* total source loss holds the last frame */
    assert(starter_artnet_merge_set(1, STARTER_ARTNET_LTP));
    a_values[0] = 10; a_values[1] = 50; b_values[0] = 20; b_values[1] = 40;
    clock_ms = 50000; handler(handler_ctx, &a, &source, 6454);
    clock_ms = 50001; handler(handler_ctx, &b, &other, 6454);
    a_values[0] = 15; handler(handler_ctx, &a, &source, 6454);
    clock_ms = 55000; handler(handler_ctx, &b, &other, 6454);
    assert(frame_data[1][1] == 15 && frame_data[1][2] == 40);
    starter_artnet_router_service(60010);
    assert(frame_data[1][1] == 20 && frame_data[1][2] == 40);
    assert(!starter_artnet_merge_set(1, (enum starter_artnet_merge)5));
    assert(!starter_artnet_route_set(3, true, 1) && !starter_artnet_route_set(1, true, 0x8000));
    puts("starter Art-Net router checks passed");
}
