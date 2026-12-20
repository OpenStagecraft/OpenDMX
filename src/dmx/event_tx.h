#ifndef ODN_EVENT_TX_H
#define ODN_EVENT_TX_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum odn_event_tx_state { EVT_IDLE, EVT_BREAK, EVT_MARK, EVT_DMA, EVT_DRAIN, EVT_GAP, EVT_PAUSED, EVT_FAILED };
struct odn_event_tx_io {
    void (*break_level)(void *ctx, bool low);
    bool (*start_dma)(void *ctx, const uint8_t *bytes, size_t length);
    void (*wait_uart)(void *ctx);
    void (*stop)(void *ctx);
    /* Replace the pending one-shot; zero cancels it, including pending events.
     * It must not expire early. All calls and events must be serialized, and
     * callbacks must not re-enter the engine. */
    void (*timer)(void *ctx, uint32_t delay_us);
};
struct odn_event_tx {
    const struct odn_event_tx_io *io;
    void *ctx;
    enum odn_event_tx_state state;
    uint32_t break_started, phase_started;
    uint16_t length;
    bool pause_requested;
    uint8_t frame[513];
};
void odn_event_tx_init(struct odn_event_tx *, const struct odn_event_tx_io *, void *);
/* Preparation requires an idle engine and a single submitting context. The
 * frame may be copied with interrupts enabled; start must be serialized with
 * timer/DMA/UART events and rechecks that the engine is still idle. */
bool odn_event_tx_prepare(struct odn_event_tx *, const uint8_t *, size_t);
bool odn_event_tx_start_prepared(struct odn_event_tx *, uint32_t now_us);
bool odn_event_tx_submit(struct odn_event_tx *, const uint8_t *, size_t, uint32_t now_us);
void odn_event_tx_timer(struct odn_event_tx *, uint32_t now_us);
void odn_event_tx_dma_done(struct odn_event_tx *, bool success, uint32_t now_us);
void odn_event_tx_uart_done(struct odn_event_tx *, uint32_t now_us);
void odn_event_tx_pause(struct odn_event_tx *);
/* Stop immediately and latch paused; caller must enforce a holdoff on resume. */
void odn_event_tx_abort_pause(struct odn_event_tx *);
void odn_event_tx_resume(struct odn_event_tx *);
void odn_event_tx_reset(struct odn_event_tx *, uint32_t now_us);
#endif
