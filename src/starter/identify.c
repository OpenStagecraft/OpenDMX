#include "identify.h"
#include "boards/board.h"
static bool active;
void starter_identify_set(bool enabled)
{
    active = enabled;
    if (enabled == (bool)BOARD_STA_ACTIVE_HIGH) gpio_set(BOARD_STA_PORT, BOARD_STA_PIN);
    else gpio_clear(BOARD_STA_PORT, BOARD_STA_PIN);
}
bool starter_identify_active(void) { return active; }
void starter_identify_init(void)
{
    rcc_periph_clock_enable(BOARD_STA_CLOCK);
    starter_identify_set(false);
    gpio_set_mode(BOARD_STA_PORT, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, BOARD_STA_PIN);
}
