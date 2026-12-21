#include "identify.h"
#include <assert.h>
#include <stdio.h>
static int level = -1, configured, clocked;
void rcc_periph_clock_enable(int peripheral) { assert(peripheral == 1); clocked++; }
void gpio_set(int port, int pin) { assert(port == 1 && pin == 12); level = 1; }
void gpio_clear(int port, int pin) { assert(port == 1 && pin == 12); level = 0; }
void gpio_set_mode(int port, int mode, int config, int pin)
{ assert(port == 1 && pin == 12 && mode == 1 && config == 1 && level == 0); configured++; }
int main(void)
{
    starter_identify_init(); assert(clocked == 1 && configured == 1 && !starter_identify_active() && level == 0);
    starter_identify_set(true); assert(starter_identify_active() && level == 1);
    starter_identify_set(false); assert(!starter_identify_active() && level == 0);
    puts("identify LED checks passed");
}
