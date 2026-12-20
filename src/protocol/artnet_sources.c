#include "artnet_sources.h"

enum odn_artnet_source_result odn_artnet_source_observe(struct odn_artnet_sources *table, uint32_t address,
                                                         uint8_t physical, uint8_t sequence, uint32_t now)
{
    struct odn_artnet_source *source = 0, *free_slot = 0;
    for (unsigned i = 0; i < ODN_ARTNET_SOURCES; ++i) {
        struct odn_artnet_source *slot = &table->slots[i];
        if (slot->active && (uint32_t)(now - slot->last_ms) >= ODN_ARTNET_SOURCE_TIMEOUT_MS) slot->active = false;
        if (slot->active && slot->address == address && slot->physical == physical) source = slot;
        else if (!slot->active && !free_slot) free_slot = slot;
    }
    if (!source) {
        if (!free_slot) return ODN_SOURCE_LIMIT;
        source = free_slot;
        source->address = address; source->physical = physical; source->sequence = 0; source->active = true;
    }
    if (sequence && source->sequence) {
        unsigned forward = ((unsigned)sequence + 255u - source->sequence) % 255u;
        if (!forward || forward > 127) return ODN_SOURCE_OLD_SEQUENCE;
    }
    source->sequence = sequence;
    source->last_ms = now;
    return ODN_SOURCE_ACCEPT;
}
