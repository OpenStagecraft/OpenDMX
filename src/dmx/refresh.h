#ifndef ODN_DMX_REFRESH_H
#define ODN_DMX_REFRESH_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Calls are serialized by the owner. submit must copy data on success. */
typedef bool (*odn_refresh_submit_fn)(void *ctx, const uint8_t *frame, size_t size);
struct odn_refresh {
    odn_refresh_submit_fn submit;
    void *ctx;
    uint32_t interval_us, last_submit_us, missed_frames;
    uint16_t length;
    bool has_frame, has_sent, enabled;
    uint8_t frame[513];
};
/* Minimum interval accommodates a full frame at 250 kbaud with break and mark. */
bool odn_refresh_init(struct odn_refresh *, odn_refresh_submit_fn, void *, uint32_t interval_us);
bool odn_refresh_update(struct odn_refresh *, const uint8_t *, size_t);
void odn_refresh_enable(struct odn_refresh *, bool);
bool odn_refresh_service(struct odn_refresh *, uint32_t now_us);
/* Includes overdue intervals while the transmitter remains busy. */
uint32_t odn_refresh_missed(const struct odn_refresh *, uint32_t now_us);
#endif
