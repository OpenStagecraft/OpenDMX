#include "output.h"
#include <assert.h>
#include <stdio.h>
struct sim { struct odn_event_tx tx; uint32_t now; unsigned starts, resumes; };
static void level(void *ctx, bool low) { (void)ctx; (void)low; }
static bool dma(void *ctx, const uint8_t *p, size_t n) { (void)p; (void)n; ++((struct sim *)ctx)->starts; return true; }
static void noop(void *ctx) { (void)ctx; }
static void timer(void *ctx, uint32_t delay) { (void)ctx; (void)delay; }
static bool submit(void *ctx, const uint8_t *p, size_t n) { struct sim *s = ctx; return odn_event_tx_submit(&s->tx, p, n, s->now); }
static void pause_tx(void *ctx) { struct sim *s = ctx; odn_event_tx_pause(&s->tx); }
static void resume_tx(void *ctx) { struct sim *s = ctx; ++s->resumes; odn_event_tx_resume(&s->tx); }
static enum odn_event_tx_state status(void *ctx) { return ((struct sim *)ctx)->tx.state; }
int main(void)
{
    const struct odn_event_tx_io txio = {level, dma, noop, noop, timer};
    const struct odn_output_io outio = {submit, pause_tx, resume_tx, status};
    struct sim s = {0}; struct odn_output o; uint8_t frame[2] = {0, 1};
    odn_event_tx_init(&s.tx, &txio, &s);
    assert(odn_output_init(&o, &outio, &s, 25000));
    assert(!odn_output_flash_ready(&o));
    assert(odn_output_update(&o, frame, sizeof frame));
    odn_output_enable(&o, true);
    odn_output_service(&o, s.now); assert(s.tx.state == EVT_BREAK);
    odn_output_quiesce(&o); assert(!odn_output_flash_ready(&o));
    s.now = 120; odn_event_tx_timer(&s.tx, s.now);
    s.now = 140; odn_event_tx_timer(&s.tx, s.now);
    s.now = 230; odn_event_tx_dma_done(&s.tx, true, s.now);
    s.now = 250; odn_event_tx_uart_done(&s.tx, s.now);
    assert(!odn_output_flash_ready(&o));
    s.now = 1210; odn_event_tx_timer(&s.tx, s.now);
    assert(odn_output_flash_ready(&o));
    s.now = 30000; odn_output_service(&o, s.now); assert(s.starts == 1);
    odn_output_unquiesce(&o); odn_output_service(&o, s.now);
    assert(s.tx.state == EVT_BREAK && !odn_output_flash_ready(&o));
    odn_output_quiesce(&o); odn_output_enable(&o, false);
    unsigned before = s.resumes;
    odn_output_unquiesce(&o); assert(s.resumes == before);
    s.now = 30120; odn_event_tx_timer(&s.tx, s.now);
    s.now = 30140; odn_event_tx_timer(&s.tx, s.now);
    s.now = 30230; odn_event_tx_dma_done(&s.tx, true, s.now);
    s.now = 30250; odn_event_tx_uart_done(&s.tx, s.now);
    s.now = 31210; odn_event_tx_timer(&s.tx, s.now);
    s.now = 60000; odn_output_service(&o, s.now); assert(s.starts == 2);
    odn_event_tx_resume(&s.tx); /* Direction owner resumes the UART when enabling output. */
    odn_output_enable(&o, true);
    odn_output_service(&o, s.now); assert(s.tx.state == EVT_BREAK);
    odn_output_quiesce(&o);
    s.now = 60120; odn_event_tx_timer(&s.tx, s.now);
    s.now = 60140; odn_event_tx_timer(&s.tx, s.now);
    s.now = 60230; odn_event_tx_dma_done(&s.tx, false, s.now);
    assert(s.tx.state == EVT_FAILED && !odn_output_flash_ready(&o));
    s.now = 61000; odn_event_tx_reset(&s.tx, s.now);
    assert(!odn_output_flash_ready(&o));
    s.now = 62210; odn_event_tx_timer(&s.tx, s.now);
    assert(odn_output_flash_ready(&o));
    odn_output_unquiesce(&o);
    s.now = 63000; odn_output_service(&o, s.now);
    assert(s.tx.state == EVT_BREAK);
    odn_output_quiesce(&o);
    odn_event_tx_abort_pause(&s.tx);
    assert(odn_output_flash_ready(&o));
    odn_event_tx_reset(&s.tx, 64000);
    odn_output_unquiesce(&o);
    assert(s.tx.state == EVT_GAP);
    s.now = 65210; odn_event_tx_timer(&s.tx, s.now);
    assert(s.tx.state == EVT_IDLE);
    puts("output pause checks passed");
}
