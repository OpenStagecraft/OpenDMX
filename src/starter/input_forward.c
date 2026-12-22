#include "input_forward.h"
#include "../protocol/artnet.h"
#include "../protocol/sacn.h"
#include <string.h>

bool odn_input_forward_init(struct odn_input_forward *f, enum odn_input_protocol protocol,
                            uint16_t universe, uint32_t destination, uint32_t timeout_ms,
                            const uint8_t cid[16], const char *name,
                            odn_input_send_fn send, void *ctx)
{
    if (!f || !send || !name || timeout_ms < 100 || timeout_ms > 86400000 ||
        (protocol != ODN_INPUT_ARTNET && protocol != ODN_INPUT_SACN)) return false;
    uint32_t first = destination >> 24;
    bool unicast = first > 0 && first < 224 && first != 127;
    bool broadcast = protocol == ODN_INPUT_ARTNET && destination == ODN_ARTNET_BROADCAST_DESTINATION;
    bool multicast = protocol == ODN_INPUT_SACN && destination == (UINT32_C(0xefff0000) | universe);
    if ((!unicast && !multicast && !broadcast) || (protocol == ODN_INPUT_ARTNET && universe > 32767) ||
        (protocol == ODN_INPUT_SACN && (!universe || universe > 63999 || !cid))) return false;
    size_t name_len = 0; while (name_len < 64 && name[name_len]) ++name_len;
    if (name_len == 64) return false;
    if (protocol == ODN_INPUT_SACN &&
        ((cid[8] & 0xc0) != 0x80 || (cid[6] >> 4) < 1 || (cid[6] >> 4) > 5)) return false;
    memset(f, 0, sizeof *f);
    f->send = send; f->ctx = ctx; f->protocol = protocol; f->universe = universe;
    f->destination = destination; f->timeout_ms = timeout_ms;
    memcpy(f->name, name, name_len);
    if (cid) memcpy(f->cid, cid, sizeof f->cid);
    return true;
}

bool odn_input_forward_frame(struct odn_input_forward *f, const uint8_t *frame, size_t length, uint32_t now)
{
    if (!f || !f->send || f->stopping || !frame || length < 2 || length > 513 || frame[0] != 0) return false;
    f->last_input_ms = now; f->seen_input = true; f->terminations_left = 0;
    uint8_t seq = f->protocol == ODN_INPUT_ARTNET ? (f->artnet_sequence == 255 ? 1 : f->artnet_sequence + 1) : f->sacn_sequence;
    size_t size = f->protocol == ODN_INPUT_ARTNET ?
        odn_artdmx_encode(f->packet, sizeof f->packet, f->universe, seq, 0, frame, length) :
        odn_sacn_encode(f->packet, sizeof f->packet, f->cid, f->name, f->universe, 100, seq, frame, length);
    if (!size || !f->send(f->ctx, f->protocol, f->destination, f->packet, size)) return false;
    if (f->protocol == ODN_INPUT_ARTNET) f->artnet_sequence = seq;
    else { ++f->sacn_sequence; f->stream_started = true; }
    return true;
}

void odn_input_forward_service(struct odn_input_forward *f, uint32_t now)
{
    if (!f || !f->send || f->protocol != ODN_INPUT_SACN) return;
    if (f->seen_input && (int32_t)(now - f->last_input_ms) >= (int32_t)f->timeout_ms) {
        f->seen_input = false;
        if (f->stream_started) { f->terminations_left = 3; f->next_termination_ms = now; }
    }
    if (!f->terminations_left || (int32_t)(now - f->next_termination_ms) < 0) return;
    const uint8_t zero = 0;
    size_t size = odn_sacn_encode(f->packet, sizeof f->packet, f->cid, f->name, f->universe,
                                  100, f->sacn_sequence, &zero, 1);
    if (!size) return;
    f->packet[112] = 0x40;
    if (f->send(f->ctx, f->protocol, f->destination, f->packet, size)) {
        ++f->sacn_sequence;
        if (!--f->terminations_left) f->stream_started = false;
    }
    f->next_termination_ms = now + 100;
}

bool odn_input_forward_stop(struct odn_input_forward *f, uint32_t now)
{
    if (!f || !f->send) return false;
    if (!f->stopping) {
        f->stopping = true;
        f->seen_input = false;
        if (f->protocol == ODN_INPUT_SACN && f->stream_started && !f->terminations_left) {
            f->terminations_left = 3;
            f->next_termination_ms = now;
        }
    }
    odn_input_forward_service(f, now);
    return !f->terminations_left;
}
