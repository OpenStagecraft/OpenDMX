#ifndef ODN_RX_ENGINE_H
#define ODN_RX_ENGINE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*odn_rx_frame_fn)(void *ctx, const uint8_t *frame, size_t length);
struct odn_rx_engine {
    odn_rx_frame_fn deliver;
    void *ctx;
    uint32_t breaks, frames, invalid_frames, errors, overflows;
    uint16_t length;
    bool collecting, damaged;
    uint8_t frame[513];
};
/* Events are serialized. The callback must copy the borrowed frame and must
 * not re-enter this engine. Frames are delivered on the following break. */
void odn_rx_init(struct odn_rx_engine *, odn_rx_frame_fn, void *);
/* Driver calls this only after positively identifying a DMX break. */
void odn_rx_break(struct odn_rx_engine *);
void odn_rx_byte(struct odn_rx_engine *, uint8_t value, bool error);
/* Finish a packet after the driver has positively identified end of input. */
void odn_rx_end(struct odn_rx_engine *);
/* Discard a partial frame and wait for a fresh break. */
void odn_rx_reset(struct odn_rx_engine *);
#endif
