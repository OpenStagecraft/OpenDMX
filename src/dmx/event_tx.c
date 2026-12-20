#include "event_tx.h"
#include <string.h>

/* Leave margin for the adapter's timestamp-to-pin transition. */
enum { BREAK_US = 120, MARK_US = 20, PACKET_MIN_US = 1210, DATA_TIMEOUT_US = 30000 };

static void fail(struct odn_event_tx *t)
{
    t->io->timer(t->ctx, 0);
    t->io->stop(t->ctx);
    t->state = EVT_FAILED;
}
void odn_event_tx_init(struct odn_event_tx *t, const struct odn_event_tx_io *io, void *ctx)
{
    memset(t, 0, sizeof *t);
    t->io = io;
    t->ctx = ctx;
}
bool odn_event_tx_prepare(struct odn_event_tx *t, const uint8_t *frame, size_t length)
{
    if (t->state != EVT_IDLE || !frame || length < 2 || length > sizeof t->frame)
        return false;
    memcpy(t->frame, frame, length);
    t->length = (uint16_t)length;
    return true;
}
bool odn_event_tx_start_prepared(struct odn_event_tx *t, uint32_t now)
{
    if (t->state != EVT_IDLE || t->length < 2 || t->length > sizeof t->frame) return false;
    t->break_started = now;
    t->state = EVT_BREAK;
    t->io->break_level(t->ctx, true);
    t->io->timer(t->ctx, BREAK_US);
    return true;
}
bool odn_event_tx_submit(struct odn_event_tx *t, const uint8_t *frame, size_t length, uint32_t now)
{
    return odn_event_tx_prepare(t, frame, length) && odn_event_tx_start_prepared(t, now);
}
void odn_event_tx_timer(struct odn_event_tx *t, uint32_t now)
{
    switch (t->state) {
    case EVT_BREAK:
        if ((uint32_t)(now - t->break_started) < BREAK_US) {
            t->io->timer(t->ctx, BREAK_US - (uint32_t)(now - t->break_started));
            break;
        }
        t->io->break_level(t->ctx, false);
        t->phase_started = now;
        t->state = EVT_MARK;
        t->io->timer(t->ctx, MARK_US);
        break;
    case EVT_MARK:
        if ((uint32_t)(now - t->phase_started) < MARK_US) {
            t->io->timer(t->ctx, MARK_US - (uint32_t)(now - t->phase_started));
            break;
        }
        t->state = EVT_DMA;
        t->phase_started = now;
        if (!t->io->start_dma(t->ctx, t->frame, t->length)) { fail(t); break; }
        t->io->timer(t->ctx, DATA_TIMEOUT_US);
        break;
    case EVT_DMA: case EVT_DRAIN:
        if ((uint32_t)(now - t->phase_started) < DATA_TIMEOUT_US)
            t->io->timer(t->ctx, DATA_TIMEOUT_US - (uint32_t)(now - t->phase_started));
        else fail(t);
        break;
    case EVT_GAP:
        if ((uint32_t)(now - t->break_started) < PACKET_MIN_US) {
            t->io->timer(t->ctx, PACKET_MIN_US - (uint32_t)(now - t->break_started));
        } else t->state = t->pause_requested ? EVT_PAUSED : EVT_IDLE;
        break;
    default: break;
    }
}
void odn_event_tx_dma_done(struct odn_event_tx *t, bool success, uint32_t now)
{
    if (t->state != EVT_DMA) return;
    if (!success || (uint32_t)(now - t->phase_started) >= DATA_TIMEOUT_US) { fail(t); return; }
    t->state = EVT_DRAIN;
    t->io->wait_uart(t->ctx);
}
void odn_event_tx_uart_done(struct odn_event_tx *t, uint32_t now)
{
    if (t->state != EVT_DRAIN) return;
    if ((uint32_t)(now - t->phase_started) >= DATA_TIMEOUT_US) { fail(t); return; }
    t->io->timer(t->ctx, 0);
    uint32_t elapsed = now - t->break_started;
    if (elapsed >= PACKET_MIN_US) t->state = t->pause_requested ? EVT_PAUSED : EVT_IDLE;
    else { t->state = EVT_GAP; t->io->timer(t->ctx, PACKET_MIN_US - elapsed); }
}
void odn_event_tx_pause(struct odn_event_tx *t)
{
    t->pause_requested = true;
    if (t->state == EVT_IDLE) t->state = EVT_PAUSED;
}
void odn_event_tx_abort_pause(struct odn_event_tx *t)
{
    t->io->timer(t->ctx, 0);
    t->io->stop(t->ctx);
    t->pause_requested = true;
    t->state = EVT_PAUSED;
}
void odn_event_tx_resume(struct odn_event_tx *t)
{
    t->pause_requested = false;
    if (t->state == EVT_PAUSED) t->state = EVT_IDLE;
}
void odn_event_tx_reset(struct odn_event_tx *t, uint32_t now)
{
    t->io->stop(t->ctx);
    /* Restart a full minimum interval from reset, even during a break. */
    t->state = EVT_GAP;
    t->break_started = now;
    t->io->timer(t->ctx, PACKET_MIN_US);
}
