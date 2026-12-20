#include "sacn_sources.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    struct odn_sacn_sources s = {0}; uint8_t out[513];
    uint8_t cid_a[16] = {1}, cid_b[16] = {2}, cid_c[16] = {3};
    uint8_t av[] = {0,100,20}, bv[] = {0,50,200,7}, cv[] = {0,9};
    struct odn_sacn_data a = {.cid=cid_a, .values=av, .value_count=3, .priority=100, .sequence=255};
    struct odn_sacn_data b = {.cid=cid_b, .values=bv, .value_count=4, .priority=100, .sequence=5};
    struct odn_sacn_data c = {.cid=cid_c, .values=cv, .value_count=2, .priority=50, .sequence=1};
    assert(odn_sacn_sources_update(&s, &a, 0xfffffff0u) == ODN_SACN_SOURCE_CHANGED);
    a.sequence = 0; assert(odn_sacn_sources_update(&s, &a, 1) == ODN_SACN_SOURCE_CHANGED);
    assert(odn_sacn_sources_update(&s, &a, 2) == ODN_SACN_SOURCE_OLD);
    assert(odn_sacn_sources_update(&s, &b, 3) == ODN_SACN_SOURCE_CHANGED);
    assert(odn_sacn_sources_render(&s, out) == 4 && out[1] == 100 && out[2] == 200 && out[3] == 7);
    assert(odn_sacn_sources_update(&s, &c, 4) == ODN_SACN_SOURCE_LIMIT);
    b.priority = 150; b.sequence = 6;
    assert(odn_sacn_sources_update(&s, &b, 5) == ODN_SACN_SOURCE_CHANGED);
    assert(odn_sacn_sources_render(&s, out) == 4 && out[1] == 50 && out[2] == 200);
    c.priority = 200; assert(odn_sacn_sources_update(&s, &c, 6) == ODN_SACN_SOURCE_CHANGED);
    assert(odn_sacn_sources_render(&s, out) == 2 && out[1] == 9);
    c.options = 0x40; c.sequence = 2; c.value_count = 1;
    assert(odn_sacn_sources_update(&s, &c, 7) == ODN_SACN_SOURCE_CHANGED);
    assert(odn_sacn_sources_render(&s, out) == 4 && out[1] == 50);
    assert(odn_sacn_sources_expire(&s, 2505));
    assert(odn_sacn_sources_render(&s, out) == 0);
    struct odn_sacn_sources seq = {0}; a.sequence = 100;
    assert(odn_sacn_sources_update(&seq, &a, 0) == ODN_SACN_SOURCE_CHANGED);
    a.sequence = 81; assert(odn_sacn_sources_update(&seq, &a, 1) == ODN_SACN_SOURCE_OLD);
    a.sequence = 80; assert(odn_sacn_sources_update(&seq, &a, 2) == ODN_SACN_SOURCE_CHANGED);
    puts("sACN source priority checks passed");
}
