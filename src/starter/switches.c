#include "switches.h"
#include "switch_debounce.h"
#include "starter.h"
#include "boards/generic_stm32f107_dual.h"

static struct odn_switch_debounce switches[STARTER_PORT_COUNT];
static bool initialized;
static bool read_switch(unsigned port)
{ return port == 0 ? !gpio_get(BOARD_DMX1_SWITCH_PORT, BOARD_DMX1_SWITCH) :
                     !gpio_get(BOARD_DMX2_SWITCH_PORT, BOARD_DMX2_SWITCH); }
void starter_switches_init(uint32_t now)
{
    rcc_periph_clock_enable(RCC_GPIOA); rcc_periph_clock_enable(RCC_GPIOD);
    gpio_set(BOARD_DMX1_SWITCH_PORT, BOARD_DMX1_SWITCH); gpio_set(BOARD_DMX2_SWITCH_PORT, BOARD_DMX2_SWITCH);
    gpio_set_mode(BOARD_DMX1_SWITCH_PORT, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN, BOARD_DMX1_SWITCH);
    gpio_set_mode(BOARD_DMX2_SWITCH_PORT, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN, BOARD_DMX2_SWITCH);
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) odn_switch_debounce_init(&switches[i], read_switch(i), now);
    initialized = true;
}
void starter_switches_service(uint32_t now)
{
    if (!initialized) return;
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) odn_switch_debounce_update(&switches[i], read_switch(i), now);
}
bool starter_switch_active(unsigned port)
{ return initialized && port < STARTER_PORT_COUNT && switches[port].active; }
bool starter_switch_locked(void)
{
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i)
        if (starter_port_settings[i].switch_action == ODN_SWITCH_LOCK && starter_switch_active(i)) return true;
    return false;
}
