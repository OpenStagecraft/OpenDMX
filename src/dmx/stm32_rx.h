#ifndef ODN_STM32_RX_H
#define ODN_STM32_RX_H
#include "rx_engine.h"
#include <stdbool.h>
#include <stdint.h>

struct odn_stm32_rx_stats {
    uint32_t breaks, frames, invalid_frames, uart_errors, overflows, queue_overflows;
};
#ifdef ODN_DEBUG
struct odn_rx_debug_stats {
    uint32_t raw_noise, raw_overrun, raw_framing, deferred_framing;
    uint16_t queue_peak;
};
bool odn_stm32_rx_get_debug(unsigned port, struct odn_rx_debug_stats *stats);
#endif
/* Caller must stop the output and its routing before starting reception.
 * All calls except the UART ISR are serialized in the main context. */
bool odn_stm32_rx_start(unsigned port, odn_rx_frame_fn deliver, void *ctx);
void odn_stm32_rx_stop(unsigned port);
void odn_stm32_rx_pause(unsigned port);
void odn_stm32_rx_resume(unsigned port);
bool odn_stm32_rx_active(unsigned port);
void odn_stm32_rx_uart_isr(unsigned port);
void odn_stm32_rx_service(unsigned port);
bool odn_stm32_rx_get_stats(unsigned port, struct odn_stm32_rx_stats *stats);
#endif
