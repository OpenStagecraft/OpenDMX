#ifndef ODN_INPUT_FORWARD_H
#define ODN_INPUT_FORWARD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Persisted destination sentinel: send legacy ArtDmx to the active subnet broadcast. */
#define ODN_ARTNET_BROADCAST_DESTINATION UINT32_MAX
enum odn_input_protocol { ODN_INPUT_ARTNET = 1, ODN_INPUT_SACN = 2 };
typedef bool (*odn_input_send_fn)(void *ctx, enum odn_input_protocol protocol,
                                  uint32_t destination, const uint8_t *packet, size_t length);
struct odn_input_forward {
    odn_input_send_fn send;
    void *ctx;
    enum odn_input_protocol protocol;
    uint32_t destination, timeout_ms, last_input_ms, next_termination_ms;
    uint16_t universe;
    uint8_t cid[16], artnet_sequence, sacn_sequence, terminations_left;
    char name[64];
    bool stream_started, seen_input, stopping;
    uint8_t packet[638];
};
/* Calls must be serialized. Destination is packed IPv4, first octet high. */
bool odn_input_forward_init(struct odn_input_forward *f, enum odn_input_protocol protocol,
                            uint16_t universe, uint32_t destination, uint32_t timeout_ms,
                            const uint8_t cid[16], const char *name,
                            odn_input_send_fn send, void *ctx);
bool odn_input_forward_frame(struct odn_input_forward *f, const uint8_t *frame, size_t length, uint32_t now_ms);
/* Emits three sACN stream-termination packets after input loss. */
void odn_input_forward_service(struct odn_input_forward *f, uint32_t now_ms);
/* Stop accepting input and finish any sACN termination packets. Call repeatedly
 * until true; keep the forwarder and network sender alive while it returns false. */
bool odn_input_forward_stop(struct odn_input_forward *f, uint32_t now_ms);
#endif
