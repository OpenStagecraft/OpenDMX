#ifndef ODN_SACN_SOURCES_H
#define ODN_SACN_SOURCES_H
#include "sacn.h"
enum { ODN_SACN_SOURCES = 2, ODN_SACN_TIMEOUT_MS = 2500 };
enum odn_sacn_source_result { ODN_SACN_SOURCE_CHANGED, ODN_SACN_SOURCE_OLD, ODN_SACN_SOURCE_LIMIT, ODN_SACN_SOURCE_IGNORED };
struct odn_sacn_source {
    uint8_t cid[16], sequence, priority;
    uint16_t length;
    uint32_t last_ms;
    bool active;
    uint8_t values[513];
};
struct odn_sacn_sources { struct odn_sacn_source slots[ODN_SACN_SOURCES]; };
/* Caller validates the packet and serializes access. */
bool odn_sacn_sources_expire(struct odn_sacn_sources *, uint32_t now_ms);
enum odn_sacn_source_result odn_sacn_sources_update(struct odn_sacn_sources *, const struct odn_sacn_data *, uint32_t now_ms);
/* Returns 0 when there are no active sources; otherwise copies a zero-start-code frame. */
size_t odn_sacn_sources_render(const struct odn_sacn_sources *, uint8_t out[513]);
#endif
