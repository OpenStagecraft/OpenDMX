#ifndef ODN_DMX_OUTPUT_H
#define ODN_DMX_OUTPUT_H
#include "event_tx.h"
#include "refresh.h"

struct odn_output_io {
    odn_refresh_submit_fn submit;
    void (*pause)(void *ctx);
    void (*resume)(void *ctx);
    enum odn_event_tx_state (*status)(void *ctx);
};
struct odn_output {
    struct odn_refresh refresh;
    const struct odn_output_io *io;
    void *ctx;
    bool enabled, quiescing;
};
bool odn_output_init(struct odn_output *, const struct odn_output_io *, void *, uint32_t interval_us);
bool odn_output_update(struct odn_output *, const uint8_t *, size_t);
void odn_output_enable(struct odn_output *, bool);
void odn_output_service(struct odn_output *, uint32_t now_us);
uint32_t odn_output_missed(const struct odn_output *, uint32_t now_us);
/* Request a pause without blocking. The caller must poll flash_ready. */
void odn_output_quiesce(struct odn_output *);
bool odn_output_flash_ready(struct odn_output *);
void odn_output_unquiesce(struct odn_output *);
#endif
