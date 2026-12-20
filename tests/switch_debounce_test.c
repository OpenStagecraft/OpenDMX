#include "switch_debounce.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
int main(void)
{
    struct odn_switch_debounce s;
    odn_switch_debounce_init(&s, false, 0);
    odn_switch_debounce_update(&s, true, 10); odn_switch_debounce_update(&s, false, 20);
    odn_switch_debounce_update(&s, true, 30); odn_switch_debounce_update(&s, true, 79);
    assert(!s.active); odn_switch_debounce_update(&s, true, 80); assert(s.active);
    odn_switch_debounce_update(&s, false, 90); odn_switch_debounce_update(&s, false, 139); assert(s.active);
    odn_switch_debounce_update(&s, false, 140); assert(!s.active);
    odn_switch_debounce_init(&s, true, UINT32_MAX - 30);
    odn_switch_debounce_update(&s, false, UINT32_MAX - 20); odn_switch_debounce_update(&s, false, 28);
    assert(s.active); odn_switch_debounce_update(&s, false, 29); assert(!s.active);
    puts("switch debounce checks passed");
}
