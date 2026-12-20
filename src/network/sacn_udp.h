#ifndef ODN_SACN_UDP_H
#define ODN_SACN_UDP_H
#include <stdbool.h>
#include <stdint.h>
#include <lwip/ip_addr.h>
#include <lwip/netif.h>
#include "../protocol/sacn.h"
typedef void (*odn_sacn_handler)(void *ctx, const struct odn_sacn_data *, const ip_addr_t *, uint16_t source_port);
struct odn_sacn_udp_stats { uint32_t packets, rejected, bind_failures, join_failures, leave_failures; };
extern volatile struct odn_sacn_udp_stats odn_sacn_stats;
/* NO_SYS main context only. Handler views are borrowed for the callback. */
bool odn_sacn_udp_init(struct netif *, odn_sacn_handler, void *ctx);
void odn_sacn_udp_set_handler(odn_sacn_handler, void *ctx);
bool odn_sacn_join(uint16_t universe);
bool odn_sacn_leave(uint16_t universe);
bool odn_sacn_udp_send(const ip_addr_t *destination, const void *data, uint16_t length);
#endif
