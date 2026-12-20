#include "event_tx.h"
#include "output.h"
#include <assert.h>
#include <stdio.h>
struct sim_port { struct odn_event_tx tx; uint32_t now; uint8_t sent; unsigned starts, stops; };
static void level(void *ctx, bool low) { (void)ctx; (void)low; }
static bool dma(void *ctx, const uint8_t *p, size_t n)
{ struct sim_port *s = ctx; assert(n == 2); s->sent = p[1]; ++s->starts; return true; }
static void wait_uart(void *ctx) { (void)ctx; }
static void stop(void *ctx) { ++((struct sim_port *)ctx)->stops; }
static void timer(void *ctx, uint32_t delay) { (void)ctx; (void)delay; }
static bool submit(void *ctx, const uint8_t *p, size_t n)
{ struct sim_port *s = ctx; return odn_event_tx_submit(&s->tx, p, n, s->now); }
static void pause_tx(void *ctx) { struct sim_port *s = ctx; odn_event_tx_pause(&s->tx); }
static void resume_tx(void *ctx) { struct sim_port *s = ctx; odn_event_tx_resume(&s->tx); }
static enum odn_event_tx_state status(void *ctx) { return ((struct sim_port *)ctx)->tx.state; }
int main(void)
{
    const struct odn_event_tx_io txio = {level, dma, wait_uart, stop, timer};
    const struct odn_output_io outio = {submit, pause_tx, resume_tx, status};
    struct sim_port s[2] = {0}; struct odn_output o[2];
    uint8_t frames[2][2] = {{0, 10}, {0, 20}};
    for (unsigned i = 0; i < 2; ++i) {
        odn_event_tx_init(&s[i].tx, &txio, &s[i]);
        assert(odn_output_init(&o[i], &outio, &s[i], 25000));
        assert(odn_output_update(&o[i], frames[i], 2));
        odn_output_enable(&o[i], true); odn_output_service(&o[i], 0);
        odn_event_tx_timer(&s[i].tx, 120); odn_event_tx_timer(&s[i].tx, 140);
    }
    assert(s[0].sent == 10 && s[1].sent == 20 && s[0].starts == 1 && s[1].starts == 1);
    frames[0][1] = 30; assert(odn_output_update(&o[0], frames[0], 2));
    odn_event_tx_dma_done(&s[0].tx, false, 230);
    odn_event_tx_dma_done(&s[1].tx, true, 230); odn_event_tx_uart_done(&s[1].tx, 250);
    odn_event_tx_timer(&s[1].tx, 1210);
    assert(s[0].tx.state == EVT_FAILED && s[0].stops == 1 && s[1].tx.state == EVT_IDLE);
    s[0].now = s[1].now = 25000;
    odn_output_service(&o[0], 25000); odn_output_service(&o[1], 25000);
    assert(s[0].tx.state == EVT_FAILED && s[1].tx.state == EVT_BREAK);
    odn_event_tx_timer(&s[1].tx, 25120); odn_event_tx_timer(&s[1].tx, 25140);
    assert(s[1].sent == 20 && s[1].starts == 2);
    puts("dual output isolation checks passed");
}
