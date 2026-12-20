#ifndef ODN_STARTER_SACN_ROUTER_H
#define ODN_STARTER_SACN_ROUTER_H
#include <stdbool.h>
#include <stdint.h>
enum starter_lighting_protocol { STARTER_PORT_DISABLED, STARTER_PORT_ARTNET, STARTER_PORT_SACN };
struct starter_sacn_stats { uint32_t routed_packets, ignored_packets, rejected_outputs, membership_errors, cleanup_overflows, old_sequences, source_limit; };
extern volatile struct starter_sacn_stats starter_sacn_stats;
bool starter_sacn_router_init(void);
void starter_sacn_router_service(uint32_t now_ms);
/* Main network context; sACN universes 1..63999, Art-Net 0..32767. */
bool starter_port_configure(unsigned port, enum starter_lighting_protocol protocol, uint16_t universe);
bool starter_port_get(unsigned port, enum starter_lighting_protocol *protocol, uint16_t *universe);
#endif
