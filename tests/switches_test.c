#include "switches.h"
#include "starter.h"
#include <assert.h>
#include <stdio.h>
struct odn_port_config starter_port_settings[STARTER_PORT_COUNT];
static int levels[3] = {0,1,1};
void rcc_periph_clock_enable(int p) { (void)p; }
void gpio_set(int p, int n) { (void)p; (void)n; }
void gpio_set_mode(int p, int m, int c, int n) { (void)p; (void)m; (void)c; (void)n; }
int gpio_get(int p, int n) { (void)n; return levels[p]; }
int main(void)
{
    starter_switches_init(0);
    assert(!starter_switch_active(0) && !starter_switch_active(1) && !starter_switch_locked());
    starter_port_settings[0].switch_action = ODN_SWITCH_LOCK;
    levels[1] = 0; starter_switches_service(1); starter_switches_service(50);
    assert(!starter_switch_locked()); starter_switches_service(51); assert(starter_switch_locked());
    starter_port_settings[0].switch_action = ODN_SWITCH_IDENTIFY; assert(!starter_switch_locked());
    starter_port_settings[1].switch_action = ODN_SWITCH_LOCK;
    levels[2] = 0; starter_switches_service(100); starter_switches_service(150); assert(starter_switch_locked());
    levels[2] = 1; starter_switches_service(200); starter_switches_service(250); assert(!starter_switch_locked());
    assert(!starter_switch_active(2));
    puts("switch action checks passed");
}
