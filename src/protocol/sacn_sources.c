#include "sacn_sources.h"
#include <string.h>

bool odn_sacn_sources_expire(struct odn_sacn_sources *s, uint32_t now)
{
    bool changed = false;
    for (unsigned i = 0; i < ODN_SACN_SOURCES; ++i)
        if (s->slots[i].active && (int32_t)(now - s->slots[i].last_ms) >= ODN_SACN_TIMEOUT_MS) {
            s->slots[i].active = false; changed = true;
        }
    return changed;
}
static bool better(uint8_t priority, const uint8_t *cid, const struct odn_sacn_source *other)
{
    return priority > other->priority || (priority == other->priority && memcmp(cid, other->cid, 16) < 0);
}
enum odn_sacn_source_result odn_sacn_sources_update(struct odn_sacn_sources *s, const struct odn_sacn_data *data, uint32_t now)
{
    if (!s || !data || !data->cid || !data->values || !data->value_count || data->value_count > 513 ||
        (!(data->options & 0x40) && (data->value_count < 2 || data->values[0])) ||
        data->priority > 200) return ODN_SACN_SOURCE_IGNORED;
    (void)odn_sacn_sources_expire(s, now);
    struct odn_sacn_source *source = NULL, *free_slot = NULL, *worst = NULL;
    for (unsigned i = 0; i < ODN_SACN_SOURCES; ++i) {
        struct odn_sacn_source *slot = &s->slots[i];
        if (slot->active && memcmp(slot->cid, data->cid, 16) == 0) source = slot;
        if (!slot->active && !free_slot) free_slot = slot;
        if (slot->active && (!worst || better(worst->priority, worst->cid, slot))) worst = slot;
    }
    if (source) {
        unsigned delta = (uint8_t)(data->sequence - source->sequence);
        int difference = delta < 128 ? (int)delta : (int)delta - 256;
        if (difference <= 0 && difference > -20) return ODN_SACN_SOURCE_OLD;
    } else {
        if (data->options & 0x40) return ODN_SACN_SOURCE_IGNORED;
        if (free_slot) source = free_slot;
        else if (worst && better(data->priority, data->cid, worst)) source = worst;
        else return ODN_SACN_SOURCE_LIMIT;
        memcpy(source->cid, data->cid, 16);
        source->active = true;
    }
    if (data->options & 0x40) { source->active = false; return ODN_SACN_SOURCE_CHANGED; }
    source->sequence = data->sequence; source->priority = data->priority;
    source->last_ms = now; source->length = data->value_count;
    memcpy(source->values, data->values, data->value_count);
    return ODN_SACN_SOURCE_CHANGED;
}
size_t odn_sacn_sources_render(const struct odn_sacn_sources *s, uint8_t out[513])
{
    unsigned highest = 0; bool any = false; size_t length = 0;
    for (unsigned i = 0; i < ODN_SACN_SOURCES; ++i)
        if (s->slots[i].active && (!any || s->slots[i].priority > highest)) { highest = s->slots[i].priority; any = true; }
    if (!any) return 0;
    memset(out, 0, 513);
    for (unsigned i = 0; i < ODN_SACN_SOURCES; ++i) {
        const struct odn_sacn_source *source = &s->slots[i];
        if (!source->active || source->priority != highest) continue;
        if (source->length > length) length = source->length;
        for (size_t channel = 1; channel < source->length; ++channel)
            if (source->values[channel] > out[channel]) out[channel] = source->values[channel];
    }
    return length;
}
