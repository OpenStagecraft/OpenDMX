#ifndef ODN_PHY_RESET_H
#define ODN_PHY_RESET_H
#include <stdbool.h>
#include <stdint.h>
struct odn_phy_reset_io {
    uint32_t (*read)(void *ctx, unsigned reg);
    bool (*write)(void *ctx, unsigned reg, uint16_t value);
    uint32_t (*now_ms)(void *ctx);
    void *ctx;
};
/* Called after the PHY reference clock is stable. Never writes reserved bits. */
bool odn_phy_soft_reset(const struct odn_phy_reset_io *io);
#endif
