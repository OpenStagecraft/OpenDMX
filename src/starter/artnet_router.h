#ifndef ODN_STARTER_ARTNET_ROUTER_H
#define ODN_STARTER_ARTNET_ROUTER_H
#include <stdbool.h>
#include <stdint.h>
#include "../protocol/artnet_route.h"
struct starter_artnet_stats { uint32_t matched_packets, unmatched_packets, rejected_outputs, old_sequences, source_limit; };
enum starter_artnet_merge { STARTER_ARTNET_HTP, STARTER_ARTNET_LTP };
extern volatile struct starter_artnet_stats starter_artnet_stats;
bool starter_artnet_router_init(void);
void starter_artnet_router_service(uint32_t now_ms);
bool starter_artnet_route_set(unsigned port, bool enabled, uint16_t universe);
const struct odn_artnet_routes *starter_artnet_routes(void);
bool starter_artnet_port_merging(unsigned port, uint32_t now_ms);
uint8_t starter_artnet_port_status(unsigned port, uint32_t now_ms);
bool starter_artnet_merge_set(unsigned port, enum starter_artnet_merge mode);
#endif
