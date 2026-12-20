#include "rx_engine.h"
#include <string.h>

void odn_rx_init(struct odn_rx_engine *rx, odn_rx_frame_fn deliver, void *ctx)
{
    memset(rx, 0, sizeof *rx);
    rx->deliver = deliver; rx->ctx = ctx;
}
void odn_rx_end(struct odn_rx_engine *rx)
{
    if (rx->collecting) {
        if (!rx->length || rx->damaged) ++rx->invalid_frames;
        else {
            ++rx->frames;
            if (rx->deliver) rx->deliver(rx->ctx, rx->frame, rx->length);
        }
    }
    rx->collecting = false; rx->damaged = false; rx->length = 0;
}
void odn_rx_break(struct odn_rx_engine *rx)
{
    ++rx->breaks;
    odn_rx_end(rx);
    rx->collecting = true; rx->damaged = false; rx->length = 0;
}
void odn_rx_byte(struct odn_rx_engine *rx, uint8_t value, bool error)
{
    if (error) { ++rx->errors; if (rx->collecting) rx->damaged = true; return; }
    if (!rx->collecting || rx->damaged) return;
    if (rx->length == sizeof rx->frame) { ++rx->overflows; rx->damaged = true; return; }
    rx->frame[rx->length++] = value;
}
void odn_rx_reset(struct odn_rx_engine *rx)
{
    rx->collecting = false; rx->damaged = false; rx->length = 0;
}
