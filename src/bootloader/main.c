#include <libopencm3/cm3/scb.h>
#include <libopencm3/stm32/iwdg.h>

#include "boards/generic_stm32f107_dual.h"
#include "odn_flash.h"
#include "install.h"

/* Allows newer applications to enable IWDG only with a compatible loader. */
__attribute__((used, section(".boot_info")))
const uint32_t odn_boot_watchdog_info[2] = { ODN_BOOT_WATCHDOG_MAGIC, ~ODN_BOOT_WATCHDOG_MAGIC };

static _Noreturn void start_application(void)
{
    const uint32_t *vectors = (const uint32_t *)ODN_APP_BASE;
    SCB_VTOR = ODN_APP_BASE;
    __asm__ volatile ("dsb\n isb\n msr msp, %0\n bx %1" :: "r" (vectors[0]), "r" (vectors[1]) : "memory");
    __builtin_unreachable();
}

int main(void)
{
    board_dmx_receive_mode();
    /* The independent watchdog survives a software reset. */
    iwdg_reset();
    if (odn_bootloader_install_pending() && odn_vectors_valid(ODN_APP_BASE, ODN_APP_CAPACITY)) {
        start_application();
    }
    for (;;) {
        /* Preserve SWD recovery for an invalid committed staging image. */
        iwdg_reset();
    }
}
