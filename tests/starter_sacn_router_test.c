#include "sacn_router.h"
#include "artnet_router.h"
#include "artnet_udp.h"
#include "sacn_udp.h"
#include "starter.h"
#include <assert.h>
#include <stdio.h>
static odn_artnet_dmx_handler artnet_handler;
static odn_sacn_handler sacn_handler;
static unsigned joins, leaves, updates[2], disables[2];
static bool fail_join, fail_leave;
u32_t sys_now(void) { return 0; }
void odn_artnet_udp_set_dmx_handler(odn_artnet_dmx_handler fn, void *ctx) { (void)ctx; artnet_handler = fn; }
void odn_sacn_udp_set_handler(odn_sacn_handler fn, void *ctx) { (void)ctx; sacn_handler = fn; }
bool odn_sacn_join(uint16_t u) { assert(u > 0 && u <= 63999); ++joins; return !fail_join; }
bool odn_sacn_leave(uint16_t u) { assert(u > 0 && u <= 63999); ++leaves; return !fail_leave; }
bool starter_lighting_update(unsigned port, const uint8_t *frame, size_t length)
{ assert(port < 2 && frame[0] == 0 && frame[1] == 42 && length == 3); ++updates[port]; return true; }
bool starter_lighting_recompute(unsigned port, const uint8_t *frame, size_t length)
{ return starter_lighting_update(port, frame, length); }
void starter_lighting_disable(unsigned port) { assert(port < 2); ++disables[port]; }
int main(void)
{
    assert(starter_artnet_router_init() && starter_sacn_router_init());
    assert(!starter_port_configure(2, STARTER_PORT_SACN, 1));
    assert(!starter_port_configure(0, (enum starter_lighting_protocol)-1, 1));
    assert(!starter_port_configure(0, STARTER_PORT_SACN, 0));
    assert(starter_port_configure(0, STARTER_PORT_SACN, 300));
    assert(joins == 1 && disables[0] == 1 && odn_artnet_route_match(starter_artnet_routes(), 0) == 0);
    uint8_t sacn_values[] = {0, 42, 99};
    uint8_t cid[16] = {1};
    struct odn_sacn_data s = {.cid = cid, .universe = 300, .values = sacn_values, .value_count = 3, .sequence = 1};
    sacn_handler(NULL, &s, NULL, 5568); assert(updates[0] == 1 && updates[1] == 0);
    s.options = 0x80; sacn_handler(NULL, &s, NULL, 5568); assert(updates[0] == 1);
    s.options = 0; s.synchronization_address = 1; sacn_handler(NULL, &s, NULL, 5568); assert(updates[0] == 1);
    uint8_t artnet_values[] = {42, 99};
    struct odn_artdmx a = {.port_address = 1, .length = 2, .data = artnet_values};
    ip_addr_t source = {0};
    artnet_handler(NULL, &a, &source, 6454); assert(updates[1] == 1);
    fail_join = true; assert(!starter_port_configure(0, STARTER_PORT_SACN, 301));
    fail_join = false; s.synchronization_address = 0; s.sequence = 2; sacn_handler(NULL, &s, NULL, 5568); assert(updates[0] == 2);
    fail_leave = true; assert(!starter_port_configure(0, STARTER_PORT_SACN, 301));
    unsigned previous_leaves = leaves;
    fail_leave = false; starter_sacn_router_service(999); assert(leaves == previous_leaves);
    starter_sacn_router_service(1000); assert(leaves == previous_leaves + 1);
    fail_leave = true; assert(!starter_port_configure(0, STARTER_PORT_ARTNET, 2));
    fail_leave = false; assert(starter_port_configure(0, STARTER_PORT_ARTNET, 2));
    assert(odn_artnet_route_match(starter_artnet_routes(), 2) == 1);
    s.universe = 300; sacn_handler(NULL, &s, NULL, 5568); assert(updates[0] == 2);
    assert(starter_port_configure(1, STARTER_PORT_DISABLED, 0));
    assert(odn_artnet_route_match(starter_artnet_routes(), 1) == 0);
    puts("starter mixed protocol routing checks passed");
}
