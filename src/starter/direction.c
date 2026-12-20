#include "direction.h"
#include <stddef.h>

enum odn_direction_mode odn_direction_requested(const struct odn_port_config *p, bool active)
{
    if (!p || !p->enabled || (unsigned)p->direction > ODN_PORT_OUTPUT) return ODN_DIRECTION_DISABLED;
    if (active && p->switch_action == ODN_SWITCH_INPUT) return ODN_DIRECTION_INPUT;
    if (active && p->switch_action == ODN_SWITCH_OUTPUT) return ODN_DIRECTION_OUTPUT;
    return p->direction == ODN_PORT_INPUT ? ODN_DIRECTION_INPUT : ODN_DIRECTION_OUTPUT;
}

bool odn_direction_init(struct odn_direction *d, const struct odn_direction_io *io, void *ctx)
{
    if (!d || !io || !io->stop || !io->start) return false;
    *d = (struct odn_direction){ .io = io, .ctx = ctx, .current = ODN_DIRECTION_DISABLED };
    return true;
}

bool odn_direction_apply(struct odn_direction *d, enum odn_direction_mode requested)
{
    if (!d || !d->io || !d->io->stop || !d->io->start ||
        (unsigned)requested > ODN_DIRECTION_OUTPUT || (unsigned)d->current > ODN_DIRECTION_OUTPUT) return false;
    if (!d->cleanup_pending && d->current == requested) return true;
    if (d->current != ODN_DIRECTION_DISABLED) {
        d->cleanup_pending = true;
        if (!d->io->stop(d->ctx, d->current)) return false;
        d->current = ODN_DIRECTION_DISABLED;
        d->cleanup_pending = false;
    }
    if (requested == ODN_DIRECTION_DISABLED) return true;
    /* Mark it before starting: a partial failure must be cleaned up too. */
    d->current = requested;
    d->cleanup_pending = true;
    if (!d->io->start(d->ctx, requested)) return false;
    d->cleanup_pending = false;
    return true;
}
