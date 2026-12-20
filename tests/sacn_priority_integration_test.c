#include "sacn_router.h"
#include "artnet_router.h"
#include "sacn_udp.h"
#include "starter.h"
#include <assert.h>
#include <stdio.h>
static uint32_t clock_ms;
static struct odn_artnet_routes routes;
static odn_sacn_handler callback;
static unsigned outputs;
static uint8_t last;
static bool blocked;
u32_t sys_now(void) { return clock_ms; }
const struct odn_artnet_routes *starter_artnet_routes(void) { return &routes; }
bool starter_artnet_route_set(unsigned port, bool enabled, uint16_t universe)
{ (void)enabled; (void)universe; return port < 2; }
void odn_sacn_udp_set_handler(odn_sacn_handler fn, void *ctx) { (void)ctx; callback = fn; }
bool odn_sacn_join(uint16_t u) { return u > 0; }
bool odn_sacn_leave(uint16_t u) { return u > 0; }
bool starter_lighting_update(unsigned port, const uint8_t *frame, size_t length)
{ assert(port == 0 && length == 2 && frame[0] == 0); if (blocked) return false; ++outputs; last = frame[1]; return true; }
bool starter_lighting_recompute(unsigned port, const uint8_t *frame, size_t length)
{ return starter_lighting_update(port, frame, length); }
void starter_lighting_disable(unsigned port) { (void)port; }
int main(void)
{
    routes.port_count = 2;
    assert(starter_sacn_router_init());
    assert(starter_port_configure(0, STARTER_PORT_SACN, 1));
    uint8_t cid_a[16] = {1}, cid_b[16] = {2}, cid_c[16] = {3};
    uint8_t av[] = {0,20}, bv[] = {0,80}, cv[] = {0,90};
    struct odn_sacn_data a = {.cid=cid_a, .values=av, .value_count=2, .universe=1, .priority=100, .sequence=250};
    struct odn_sacn_data b = {.cid=cid_b, .values=bv, .value_count=2, .universe=1, .priority=150, .sequence=0};
    struct odn_sacn_data c = {.cid=cid_c, .values=cv, .value_count=2, .universe=1, .priority=200, .sequence=0};
    callback(NULL, &a, NULL, 5568); assert(last == 20);
    clock_ms = 100; callback(NULL, &b, NULL, 5568); assert(last == 80);
    clock_ms = 200; a.sequence = 251; av[1] = 30; callback(NULL, &a, NULL, 5568); assert(last == 80);
    clock_ms = 300; b.sequence = 1; b.options = 0x40; b.value_count = 1;
    callback(NULL, &b, NULL, 5568); assert(last == 30);
    clock_ms = 400; callback(NULL, &a, NULL, 5568); assert(starter_sacn_stats.old_sequences == 1);
    clock_ms = 1000; callback(NULL, &c, NULL, 5568); assert(last == 90);
    clock_ms = 2000; a.sequence = 252; callback(NULL, &a, NULL, 5568); assert(last == 90);
    clock_ms = 3000; a.sequence = 253; callback(NULL, &a, NULL, 5568); assert(last == 90);
    clock_ms = 3500; starter_sacn_router_service(clock_ms); assert(last == 30);
    clock_ms = 4000; blocked = true; a.sequence = 254; av[1] = 44;
    callback(NULL, &a, NULL, 5568); assert(last == 30);
    blocked = false; callback(NULL, &a, NULL, 5568); assert(last == 44);
    unsigned previous = outputs;
    clock_ms = 6500; starter_sacn_router_service(clock_ms);
    assert(outputs == previous && last == 44); /* hold last on total loss */
    puts("sACN priority, termination and expiry integration checks passed");
}
