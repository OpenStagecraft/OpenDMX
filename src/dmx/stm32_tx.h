#ifndef ODN_STM32_TX_H
#define ODN_STM32_TX_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "event_tx.h"
/* Zero-based port; reserve TIM2/3, USART1/2, DMA1 channels 4/7 and DWT.
 * Initialize after clocks and Ethernet; wait 20 us or reset before submission.
 * Reset holds the engine busy for at least 1.21 ms. Calls use main context. */
bool odn_stm32_tx_init(unsigned port);
bool odn_stm32_tx_submit(unsigned port, const uint8_t *frame, size_t length);
enum odn_event_tx_state odn_stm32_tx_status(unsigned port);
void odn_stm32_tx_pause(unsigned port);
void odn_stm32_tx_abort_pause(unsigned port);
void odn_stm32_tx_resume(unsigned port);
void odn_stm32_tx_reset(unsigned port);
#endif
