#include "sacn.h"
#include <string.h>
static void put16(uint8_t *p, uint16_t n) { p[0] = (uint8_t)(n >> 8); p[1] = (uint8_t)n; }
static void pdu(uint8_t *p, size_t n) { put16(p, (uint16_t)(0x7000u | n)); }
size_t odn_sacn_encode(uint8_t *out, size_t capacity, const uint8_t cid[16],
                       const char *name, uint16_t universe, uint8_t priority,
                       uint8_t sequence, const uint8_t *frame, size_t frame_length)
{
    if (!out || !cid || !name || !frame || !universe || universe > 63999 ||
        priority > 200 || !frame_length || frame_length > 513 || capacity < 125 + frame_length) return 0;
    size_t name_length = 0;
    while (name_length < 64 && name[name_length]) ++name_length;
    bool cid_nonzero = false;
    for (size_t i = 0; i < 16; ++i) cid_nonzero |= cid[i] != 0;
    if (name_length == 64 || !cid_nonzero) return 0;
    size_t length = 125 + frame_length;
    memset(out, 0, 125);
    put16(out, 0x10);
    memcpy(out + 4, "ASC-E1.17", 9);
    pdu(out + 16, length - 16); out[21] = 4;
    memcpy(out + 22, cid, 16);
    pdu(out + 38, length - 38); out[43] = 2;
    memcpy(out + 44, name, name_length);
    out[108] = priority; out[111] = sequence;
    put16(out + 113, universe);
    pdu(out + 115, length - 115); out[117] = 2; out[118] = 0xa1;
    put16(out + 121, 1); put16(out + 123, (uint16_t)frame_length);
    memcpy(out + 125, frame, frame_length);
    return length;
}
