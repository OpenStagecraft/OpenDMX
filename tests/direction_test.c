#include "direction.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

struct fake { char calls[32]; unsigned count; bool stop_ok, start_ok; };
static bool stop(void *ctx, enum odn_direction_mode mode)
{
    struct fake *f = ctx; f->calls[f->count++] = mode == ODN_DIRECTION_INPUT ? 'i' : 'o';
    return f->stop_ok;
}
static bool start(void *ctx, enum odn_direction_mode mode)
{
    struct fake *f = ctx; f->calls[f->count++] = mode == ODN_DIRECTION_INPUT ? 'I' : 'O';
    return f->start_ok;
}
int main(void)
{
    struct odn_port_config p = { .enabled = true, .direction = ODN_PORT_OUTPUT, .switch_action = ODN_SWITCH_INPUT };
    assert(odn_direction_requested(&p, false) == ODN_DIRECTION_OUTPUT);
    assert(odn_direction_requested(&p, true) == ODN_DIRECTION_INPUT);
    p.direction = ODN_PORT_INPUT; p.switch_action = ODN_SWITCH_OUTPUT;
    assert(odn_direction_requested(&p, false) == ODN_DIRECTION_INPUT);
    assert(odn_direction_requested(&p, true) == ODN_DIRECTION_OUTPUT);
    p.enabled = false; assert(odn_direction_requested(&p, true) == ODN_DIRECTION_DISABLED);
    assert(odn_direction_requested(NULL, true) == ODN_DIRECTION_DISABLED);
    struct fake f = { .stop_ok = true, .start_ok = true };
    const struct odn_direction_io io = { stop, start };
    struct odn_direction d;
    assert(!odn_direction_init(NULL, &io, &f));
    assert(odn_direction_init(&d, &io, &f));
    assert(odn_direction_apply(&d, ODN_DIRECTION_OUTPUT));
    assert(odn_direction_apply(&d, ODN_DIRECTION_INPUT));
    assert(odn_direction_apply(&d, ODN_DIRECTION_INPUT));
    assert(odn_direction_apply(&d, ODN_DIRECTION_DISABLED));
    assert(f.count == 4 && memcmp(f.calls, "OoIi", 4) == 0);
    f.count = 0; f.start_ok = false;
    assert(!odn_direction_apply(&d, ODN_DIRECTION_OUTPUT));
    f.stop_ok = false; f.start_ok = true;
    assert(!odn_direction_apply(&d, ODN_DIRECTION_INPUT));
    assert(f.count == 2 && memcmp(f.calls, "Oo", 2) == 0);
    f.stop_ok = true;
    assert(odn_direction_apply(&d, ODN_DIRECTION_INPUT));
    assert(f.count == 4 && memcmp(f.calls, "OooI", 4) == 0);
    f.stop_ok = false;
    assert(!odn_direction_apply(&d, ODN_DIRECTION_OUTPUT));
    assert(f.count == 5 && f.calls[4] == 'i');
    f.stop_ok = true;
    assert(odn_direction_apply(&d, ODN_DIRECTION_INPUT));
    assert(f.count == 7 && f.calls[5] == 'i' && f.calls[6] == 'I');
    assert(!odn_direction_apply(&d, (enum odn_direction_mode)99));
    puts("direction transition checks passed");
}
