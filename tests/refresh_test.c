#include "refresh.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
struct fake { bool ready; unsigned count; size_t size; uint8_t frame[513]; };
static bool submit(void *ctx, const uint8_t *frame, size_t size)
{
    struct fake *f = ctx;
    if (!f->ready) return false;
    memcpy(f->frame, frame, size); f->size = size; ++f->count;
    return true;
}
int main(void)
{
    struct fake f = {.ready = true}; struct odn_refresh r;
    uint8_t frame[513] = {0}; frame[1] = 42;
    assert(!odn_refresh_init(&r, submit, &f, 24999));
    assert(odn_refresh_init(&r, submit, &f, 25000));
    assert(!odn_refresh_update(&r, frame, 514));
    assert(odn_refresh_update(&r, frame, sizeof frame));
    assert(!odn_refresh_service(&r, 0));
    odn_refresh_enable(&r, true);
    assert(odn_refresh_service(&r, 0xfffffff0u));
    frame[1] = 99;
    assert(odn_refresh_update(&r, frame, sizeof frame));
    assert(f.frame[1] == 42 && !odn_refresh_service(&r, 24983));
    f.ready = false; assert(!odn_refresh_service(&r, 24984));
    f.ready = true; assert(odn_refresh_service(&r, 24984));
    assert(f.count == 2 && f.size == 513 && f.frame[1] == 99);
    f.ready = false;
    assert(!odn_refresh_service(&r, 99984));
    assert(odn_refresh_missed(&r, 99984) == 2);
    f.ready = true; assert(odn_refresh_service(&r, 99984));
    assert(odn_refresh_missed(&r, 99984) == 2);
    assert(!odn_refresh_service(&r, 99985));
    assert(odn_refresh_missed(&r, 99985) == 2);
    odn_refresh_enable(&r, false); assert(!odn_refresh_service(&r, 125000));
    assert(odn_refresh_missed(&r, 1000000) == 2);
    odn_refresh_enable(&r, true); assert(odn_refresh_service(&r, 125000));
    r.missed_frames = UINT32_MAX - 1;
    assert(odn_refresh_missed(&r, 225000) == UINT32_MAX);
    puts("refresh checks passed");
}
