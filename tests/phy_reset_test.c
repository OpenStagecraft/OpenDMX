#include "phy_reset.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
struct fake { uint32_t now, reads; unsigned clear_after; bool write_ok, fail_read; };
static uint32_t clock_read(void *ctx) { return ((struct fake *)ctx)->now++; }
static bool write_reg(void *ctx, unsigned reg, uint16_t value)
{ struct fake *f = ctx; assert(reg == 0 && value == 0x8000); return f->write_ok; }
static uint32_t read_reg(void *ctx, unsigned reg)
{ struct fake *f = ctx; assert(reg == 0); ++f->reads; return f->fail_read ? UINT32_MAX : f->reads > f->clear_after ? 0x3000 : 0x8000; }
int main(void)
{
    struct fake f = {.write_ok = true, .clear_after = 3};
    struct odn_phy_reset_io io = {read_reg, write_reg, clock_read, &f};
    assert(odn_phy_soft_reset(&io) && f.reads == 4);
    f = (struct fake){.write_ok = true, .clear_after = 1000, .now = UINT32_MAX - 200};
    assert(!odn_phy_soft_reset(&io) && f.reads == 500);
    f = (struct fake){.write_ok = true, .fail_read = true};
    assert(!odn_phy_soft_reset(&io) && f.reads == 1);
    f = (struct fake){.write_ok = false}; assert(!odn_phy_soft_reset(&io) && !f.reads);
    assert(!odn_phy_soft_reset(NULL));
    puts("PHY reset checks passed");
}
