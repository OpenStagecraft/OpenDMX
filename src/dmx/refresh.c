#include "refresh.h"
#include <string.h>

static uint32_t saturating_add(uint32_t a, uint32_t b)
{
    return UINT32_MAX - a < b ? UINT32_MAX : a + b;
}
static uint32_t overdue(const struct odn_refresh *r, uint32_t now)
{
    if (!r->enabled || !r->has_sent) return 0;
    uint32_t intervals = (uint32_t)(now - r->last_submit_us) / r->interval_us;
    return intervals > 1 ? intervals - 1 : 0;
}
uint32_t odn_refresh_missed(const struct odn_refresh *r, uint32_t now)
{
    return saturating_add(r->missed_frames, overdue(r, now));
}
bool odn_refresh_init(struct odn_refresh *r, odn_refresh_submit_fn submit, void *ctx, uint32_t interval)
{
    if (!r || !submit || interval < 25000 || interval > 1000000) return false;
    memset(r, 0, sizeof *r);
    r->submit = submit;
    r->ctx = ctx;
    r->interval_us = interval;
    return true;
}
bool odn_refresh_update(struct odn_refresh *r, const uint8_t *data, size_t length)
{
    if (!r || !data || length < 2 || length > sizeof r->frame) return false;
    memcpy(r->frame, data, length);
    r->length = (uint16_t)length;
    r->has_frame = true;
    return true;
}
void odn_refresh_enable(struct odn_refresh *r, bool enabled)
{
    r->enabled = enabled;
    if (!enabled) r->has_sent = false;
}
bool odn_refresh_service(struct odn_refresh *r, uint32_t now)
{
    if (!r->enabled || !r->has_frame ||
        (r->has_sent && (uint32_t)(now - r->last_submit_us) < r->interval_us)) return false;
    if (!r->submit(r->ctx, r->frame, r->length)) return false;
    r->missed_frames = saturating_add(r->missed_frames, overdue(r, now));
    r->last_submit_us = now;
    r->has_sent = true;
    return true;
}
