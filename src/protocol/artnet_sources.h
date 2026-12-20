#ifndef ODN_ARTNET_SOURCES_H
#define ODN_ARTNET_SOURCES_H
#include <stdbool.h>
#include <stdint.h>
enum { ODN_ARTNET_SOURCES = 2, ODN_ARTNET_SOURCE_TIMEOUT_MS = 10000 };
enum odn_artnet_source_result { ODN_SOURCE_ACCEPT, ODN_SOURCE_OLD_SEQUENCE, ODN_SOURCE_LIMIT };
struct odn_artnet_source {
    uint32_t address, last_ms;
    uint8_t physical, sequence;
    bool active;
};
struct odn_artnet_sources { struct odn_artnet_source slots[ODN_ARTNET_SOURCES]; };
/* address is an opaque, consistently encoded IPv4 address. Main context only. */
enum odn_artnet_source_result odn_artnet_source_observe(struct odn_artnet_sources *, uint32_t address,
                                                         uint8_t physical, uint8_t sequence, uint32_t now_ms);
#endif
