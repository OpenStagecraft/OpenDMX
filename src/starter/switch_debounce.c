#include "switch_debounce.h"
void odn_switch_debounce_init(struct odn_switch_debounce *s, bool active, uint32_t now)
{ s->active = active; s->candidate = active; s->since_ms = now; }
void odn_switch_debounce_update(struct odn_switch_debounce *s, bool raw, uint32_t now)
{
    if (raw != s->candidate) { s->candidate = raw; s->since_ms = now; }
    else if (raw != s->active && (uint32_t)(now - s->since_ms) >= 50) s->active = raw;
}
