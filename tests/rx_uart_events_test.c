#include "rx_uart_events.h"
#include <assert.h>
#include <stdio.h>
static uint16_t events[16]; static unsigned n;
static void emit(void *ctx, uint16_t event) { (void)ctx; events[n++] = event; }
int main(void)
{
    struct odn_rx_uart_events s = {0};
    odn_rx_uart_event(&s, ODN_RX_FLAG_FRAMING | ODN_RX_FLAG_BYTE, 0, emit, 0);
    assert(n == 0 && s.pending_framing);
    odn_rx_uart_event(&s, ODN_RX_FLAG_BREAK, 0, emit, 0);
    odn_rx_uart_event(&s, ODN_RX_FLAG_BYTE, 23, emit, 0);
    assert(n == 2 && events[0] == ODN_RX_UART_BREAK && events[1] == 23);
    odn_rx_uart_event(&s, ODN_RX_FLAG_FRAMING | ODN_RX_FLAG_BYTE, 0, emit, 0);
    odn_rx_uart_event(&s, ODN_RX_FLAG_BYTE, 24, emit, 0);
    assert(n == 4 && events[2] == ODN_RX_UART_ERROR && events[3] == 24);
    odn_rx_uart_event(&s, ODN_RX_FLAG_BREAK | ODN_RX_FLAG_BYTE, 42, emit, 0);
    assert(n == 6 && events[4] == ODN_RX_UART_BREAK && events[5] == 42);
    odn_rx_uart_event(&s, ODN_RX_FLAG_NOISE | ODN_RX_FLAG_BYTE, 55, emit, 0);
    assert(n == 8 && events[6] == ODN_RX_UART_ERROR && events[7] == 55);
    odn_rx_uart_event(&s, ODN_RX_FLAG_BREAK | ODN_RX_FLAG_FRAMING | ODN_RX_FLAG_BYTE, 0, emit, 0);
    assert(n == 9 && events[8] == ODN_RX_UART_BREAK);
#ifdef ODN_DEBUG
    assert(s.raw_framing == 3 && s.deferred_framing == 1 && s.raw_noise == 1 && s.raw_overrun == 0);
    odn_rx_uart_event(&s, ODN_RX_FLAG_OVERRUN | ODN_RX_FLAG_NOISE, 0, emit, 0);
    assert(s.raw_overrun == 1 && s.raw_noise == 2 && s.deferred_framing == 1);
#endif
    puts("DMX UART event checks passed");
}
