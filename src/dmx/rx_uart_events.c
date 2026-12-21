#include "rx_uart_events.h"
void odn_rx_uart_event(struct odn_rx_uart_events *s, unsigned flags, uint8_t byte,
                       odn_rx_event_fn emit, void *ctx)
{
#ifdef ODN_DEBUG
    if (flags & ODN_RX_FLAG_NOISE) ++s->raw_noise;
    if (flags & ODN_RX_FLAG_OVERRUN) ++s->raw_overrun;
    if (flags & ODN_RX_FLAG_FRAMING) ++s->raw_framing;
    if (s->pending_framing && (flags & ODN_RX_FLAG_BYTE) &&
        !(flags & (ODN_RX_FLAG_FRAMING | ODN_RX_FLAG_BREAK | ODN_RX_FLAG_OVERRUN | ODN_RX_FLAG_NOISE)))
        ++s->deferred_framing;
#endif
    if (flags & (ODN_RX_FLAG_OVERRUN | ODN_RX_FLAG_NOISE)) {
        emit(ctx, ODN_RX_UART_ERROR); s->pending_framing = false;
    }
    if (flags & ODN_RX_FLAG_BREAK) {
        s->pending_framing = false;
        emit(ctx, ODN_RX_UART_BREAK);
    }
    if (flags & ODN_RX_FLAG_FRAMING) {
        if (!(flags & ODN_RX_FLAG_BREAK)) s->pending_framing = true;
        return;
    }
    if (flags & ODN_RX_FLAG_BYTE) {
        if (s->pending_framing) { emit(ctx, ODN_RX_UART_ERROR); s->pending_framing = false; }
        emit(ctx, byte);
    }
}
