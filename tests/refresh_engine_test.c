#include "event_tx.h"
#include "refresh.h"
#include <assert.h>
#include <stdio.h>
struct sim { struct odn_event_tx tx; uint32_t now, delay; const uint8_t *dma_frame; };
static void level(void *ctx, bool low) { (void)ctx; (void)low; }
static bool dma(void *ctx, const uint8_t *frame, size_t length)
{ struct sim *s = ctx; assert(length == 513); s->dma_frame = frame; return true; }
static void wait_uart(void *ctx) { (void)ctx; }
static void stop(void *ctx) { (void)ctx; }
static void timer(void *ctx, uint32_t delay) { ((struct sim *)ctx)->delay = delay; }
static bool submit(void *ctx, const uint8_t *frame, size_t length)
{ struct sim *s = ctx; return odn_event_tx_submit(&s->tx, frame, length, s->now); }
int main(void)
{
    const struct odn_event_tx_io io = {level, dma, wait_uart, stop, timer};
    struct sim s = {0}; struct odn_refresh r; uint8_t frame[513] = {0};
    odn_event_tx_init(&s.tx, &io, &s);
    assert(odn_refresh_init(&r, submit, &s, 25000));
    frame[1] = 10; assert(odn_refresh_update(&r, frame, sizeof frame));
    odn_refresh_enable(&r, true); assert(odn_refresh_service(&r, s.now));
    s.now = 120; odn_event_tx_timer(&s.tx, s.now);
    s.now = 140; odn_event_tx_timer(&s.tx, s.now);
    assert(s.dma_frame[1] == 10);
    frame[1] = 20; assert(odn_refresh_update(&r, frame, sizeof frame));
    assert(s.dma_frame[1] == 10);
    s.now = 22600; odn_event_tx_dma_done(&s.tx, true, s.now);
    s.now = 22700; odn_event_tx_uart_done(&s.tx, s.now);
    assert(s.tx.state == EVT_IDLE);
    s.now = 25000; assert(odn_refresh_service(&r, s.now));
    s.now = 25120; odn_event_tx_timer(&s.tx, s.now);
    s.now = 25140; odn_event_tx_timer(&s.tx, s.now);
    assert(s.dma_frame[1] == 20);
    puts("refresh and transmitter integration checks passed");
}
