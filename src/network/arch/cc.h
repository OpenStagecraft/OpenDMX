#ifndef ODN_LWIP_CC_H
#define ODN_LWIP_CC_H

#include <stdint.h>

uint32_t odn_network_random(void);
#define LWIP_RAND() odn_network_random()
#define LWIP_PLATFORM_DIAG(message) do { } while (0)
#define LWIP_PLATFORM_ASSERT(message) do { __builtin_trap(); } while (0)

#endif
