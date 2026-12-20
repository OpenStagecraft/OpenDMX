#include "event_tx.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
struct mock { bool low, dma_ok; unsigned stops, waits, starts; uint32_t timer; const uint8_t *data; size_t length; };
static void level(void *c, bool low) { ((struct mock *)c)->low = low; }
static bool dma(void *c, const uint8_t *p, size_t n) { struct mock *m = c; m->data = p; m->length = n; ++m->starts; return m->dma_ok; }
static void wait_uart(void *c) { ++((struct mock *)c)->waits; }
static void stop(void *c) { ++((struct mock *)c)->stops; }
static void timer(void *c, uint32_t delay) { ((struct mock *)c)->timer = delay; }
static const struct odn_event_tx_io io = {level, dma, wait_uart, stop, timer};
int main(void)
{
    struct mock m = {.dma_ok = true}; struct odn_event_tx t;
    uint8_t frame[] = {0, 42};
    odn_event_tx_init(&t, &io, &m);
    assert(!odn_event_tx_submit(&t, frame, 1, 0));
    assert(!odn_event_tx_start_prepared(&t, 0));
    assert(odn_event_tx_prepare(&t, frame, 2));
    odn_event_tx_pause(&t);
    assert(!odn_event_tx_start_prepared(&t, 0));
    odn_event_tx_resume(&t);
    assert(odn_event_tx_submit(&t, frame, 2, 0xfffffff0u));
    frame[1] = 99;
    assert(m.low && m.timer == 120);
    odn_event_tx_timer(&t, 104); assert(!m.low && m.timer == 20);
    odn_event_tx_timer(&t, 124); assert(t.state == EVT_DMA && m.data[1] == 42 && m.timer == 30000);
    odn_event_tx_pause(&t);
    odn_event_tx_dma_done(&t, true, 200); assert(t.state == EVT_DRAIN && m.waits == 1);
    odn_event_tx_uart_done(&t, 212); assert(t.state == EVT_GAP && m.timer == 982);
    odn_event_tx_timer(&t, 1194); assert(t.state == EVT_PAUSED);
    assert(!odn_event_tx_submit(&t, frame, 2, 1194));
    odn_event_tx_resume(&t); assert(t.state == EVT_IDLE);
    assert(odn_event_tx_submit(&t, frame, 2, 2000));
    odn_event_tx_timer(&t, 2120); odn_event_tx_timer(&t, 2140);
    odn_event_tx_dma_done(&t, false, 2200); assert(t.state == EVT_FAILED && m.stops == 1 && m.timer == 0);
    odn_event_tx_reset(&t, 2200); assert(m.timer == 1210 && t.state == EVT_GAP);
    odn_event_tx_timer(&t, 3300); assert(t.state == EVT_GAP && m.timer == 110);
    odn_event_tx_timer(&t, 3410); assert(t.state == EVT_IDLE);
    assert(odn_event_tx_submit(&t, frame, 2, 4000));
    odn_event_tx_timer(&t, 4119); assert(t.state == EVT_BREAK && m.timer == 1);
    odn_event_tx_timer(&t, 4120);
    odn_event_tx_timer(&t, 4139); assert(t.state == EVT_MARK && m.timer == 1);
    odn_event_tx_timer(&t, 4140);
    odn_event_tx_timer(&t, 34139); assert(t.state == EVT_DMA && m.timer == 1);
    odn_event_tx_timer(&t, 34140); assert(t.state == EVT_FAILED && m.stops == 3);
    odn_event_tx_reset(&t, 35000); odn_event_tx_timer(&t, 36210);
    assert(odn_event_tx_submit(&t, frame, 2, 40000));
    odn_event_tx_timer(&t, 40120); odn_event_tx_timer(&t, 40140);
    /* A late DMA interrupt cannot bypass the deadline when the timer is delayed. */
    odn_event_tx_dma_done(&t, true, 70140);
    assert(t.state == EVT_FAILED);
    odn_event_tx_reset(&t, 71000); odn_event_tx_timer(&t, 72210);
    assert(odn_event_tx_submit(&t, frame, 2, 73000));
    odn_event_tx_timer(&t, 73120); odn_event_tx_timer(&t, 73140);
    odn_event_tx_dma_done(&t, true, 73200);
    odn_event_tx_uart_done(&t, 103140);
    assert(t.state == EVT_FAILED);
    /* Pause is acknowledged only after the active frame and gap finish. */
    for (unsigned phase = 0; phase < 4; ++phase) {
        struct mock p = {.dma_ok = true}; struct odn_event_tx x;
        odn_event_tx_init(&x, &io, &p);
        assert(odn_event_tx_submit(&x, frame, 2, 0));
        if (phase >= 1) odn_event_tx_timer(&x, 120);
        if (phase >= 2) odn_event_tx_timer(&x, 140);
        if (phase >= 3) odn_event_tx_dma_done(&x, true, 230);
        odn_event_tx_pause(&x);
        assert(x.state != EVT_PAUSED);
        if (phase < 1) odn_event_tx_timer(&x, 120);
        if (phase < 2) odn_event_tx_timer(&x, 140);
        if (phase < 3) odn_event_tx_dma_done(&x, true, 230);
        odn_event_tx_uart_done(&x, 250);
        assert(x.state == EVT_GAP);
        odn_event_tx_timer(&x, 1210);
        assert(x.state == EVT_PAUSED);
    }
    /* A Flash request may abort in any phase; late events must be ignored. */
    for (unsigned phase = 0; phase < 4; ++phase) {
        struct mock p = {.dma_ok = true}; struct odn_event_tx x;
        odn_event_tx_init(&x, &io, &p);
        assert(odn_event_tx_submit(&x, frame, 2, 0));
        if (phase >= 1) odn_event_tx_timer(&x, 120);
        if (phase >= 2) odn_event_tx_timer(&x, 140);
        if (phase >= 3) odn_event_tx_dma_done(&x, true, 230);
        odn_event_tx_abort_pause(&x);
        assert(x.state == EVT_PAUSED && x.pause_requested && p.stops == 1 && p.timer == 0);
        odn_event_tx_dma_done(&x, true, 240); odn_event_tx_uart_done(&x, 250);
        odn_event_tx_timer(&x, 500);
        assert(x.state == EVT_PAUSED);
        odn_event_tx_reset(&x, 1000); odn_event_tx_resume(&x);
        assert(!odn_event_tx_submit(&x, frame, 2, 1000));
        odn_event_tx_timer(&x, 2210);
        assert(x.state == EVT_IDLE);
    }
    {
        struct mock p = {.dma_ok = false}; struct odn_event_tx x;
        uint8_t maximum[513] = {0};
        odn_event_tx_init(&x, &io, &p);
        assert(!odn_event_tx_submit(&x, maximum, sizeof maximum + 1, 0));
        assert(odn_event_tx_submit(&x, maximum, sizeof maximum, 0));
        odn_event_tx_timer(&x, 120); odn_event_tx_timer(&x, 140);
        assert(x.state == EVT_FAILED && p.length == 513 && p.stops == 1 && p.timer == 0);
        odn_event_tx_dma_done(&x, true, 200);
        odn_event_tx_uart_done(&x, 300);
        assert(x.state == EVT_FAILED);
    }
    {
        struct mock p = {.dma_ok = true}; struct odn_event_tx x;
        odn_event_tx_init(&x, &io, &p);
        assert(odn_event_tx_submit(&x, frame, 2, 0));
        odn_event_tx_pause(&x); odn_event_tx_resume(&x);
        odn_event_tx_timer(&x, 120); odn_event_tx_timer(&x, 140);
        odn_event_tx_dma_done(&x, true, 230); odn_event_tx_uart_done(&x, 250);
        odn_event_tx_timer(&x, 1210);
        assert(x.state == EVT_IDLE);
    }
    puts("event transmitter checks passed");
}
