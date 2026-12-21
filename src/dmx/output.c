#include "output.h"
#include <string.h>

bool odn_output_init(struct odn_output *o, const struct odn_output_io *io, void *ctx, uint32_t interval)
{
    if (!o || !io || !io->submit || !io->pause || !io->resume || !io->status) return false;
    memset(o, 0, sizeof *o);
    if (!odn_refresh_init(&o->refresh, io->submit, ctx, interval)) return false;
    o->io = io; o->ctx = ctx;
    return true;
}
bool odn_output_update(struct odn_output *o, const uint8_t *frame, size_t length)
{
    return odn_refresh_update(&o->refresh, frame, length);
}
void odn_output_enable(struct odn_output *o, bool enabled)
{
    o->enabled = enabled;
    odn_refresh_enable(&o->refresh, enabled && !o->quiescing);
}
void odn_output_service(struct odn_output *o, uint32_t now)
{
    (void)odn_refresh_service(&o->refresh, now);
}
uint32_t odn_output_missed(const struct odn_output *o, uint32_t now)
{
    return odn_refresh_missed(&o->refresh, now);
}
void odn_output_quiesce(struct odn_output *o)
{
    if (o->quiescing) return;
    o->quiescing = true;
    odn_refresh_enable(&o->refresh, false);
    o->io->pause(o->ctx);
}
bool odn_output_flash_ready(struct odn_output *o)
{
    return o->quiescing && o->io->status(o->ctx) == EVT_PAUSED;
}
void odn_output_unquiesce(struct odn_output *o)
{
    if (!o->quiescing) return;
    /* A disabled output may share its UART with an active receiver. */
    if (o->enabled) o->io->resume(o->ctx);
    o->quiescing = false;
    odn_refresh_enable(&o->refresh, o->enabled);
}
