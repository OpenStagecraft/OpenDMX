#include "phy_reset.h"
#include <stddef.h>
bool odn_phy_soft_reset(const struct odn_phy_reset_io *io)
{
    if (!io || !io->read || !io->write || !io->now_ms || !io->write(io->ctx, 0, 0x8000)) return false;
    const uint32_t start = io->now_ms(io->ctx);
    do {
        const uint32_t control = io->read(io->ctx, 0);
        if (control > UINT16_MAX) return false;
        if (!(control & 0x8000)) return true;
    } while ((uint32_t)(io->now_ms(io->ctx) - start) < 500);
    return false;
}
