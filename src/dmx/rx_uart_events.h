#ifndef ODN_RX_UART_EVENTS_H
#define ODN_RX_UART_EVENTS_H
#include <stdbool.h>
#include <stdint.h>
enum { ODN_RX_UART_BREAK = 0x100, ODN_RX_UART_ERROR = 0x101 };
enum { ODN_RX_FLAG_BYTE = 1, ODN_RX_FLAG_BREAK = 2, ODN_RX_FLAG_FRAMING = 4,
       ODN_RX_FLAG_OVERRUN = 8, ODN_RX_FLAG_NOISE = 16 };
struct odn_rx_uart_events {
    bool pending_framing;
#ifdef ODN_DEBUG
    uint32_t raw_noise, raw_overrun, raw_framing, deferred_framing;
#endif
};
typedef void (*odn_rx_event_fn)(void *ctx, uint16_t event);
/* A framing error during a break is deferred until a break or clean byte
 * distinguishes it from an invalid slot. Events are emitted in wire order. */
void odn_rx_uart_event(struct odn_rx_uart_events *state, unsigned flags, uint8_t byte,
                       odn_rx_event_fn emit, void *ctx);
#endif
