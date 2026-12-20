#include "artnet.h"
#include <string.h>

size_t odn_artdmx_encode(uint8_t *out, size_t capacity, uint16_t port_address,
                         uint8_t sequence, uint8_t physical,
                         const uint8_t *frame, size_t frame_length)
{
    if (!out || !frame || frame_length < 2 || frame_length > 513 ||
        frame[0] != 0 || port_address > 0x7fff) return 0;
    size_t slots = frame_length - 1;
    size_t length = (slots + 1) & ~(size_t)1;
    if (capacity < 18 + length) return 0;
    memcpy(out, "Art-Net", 8);
    out[8] = 0; out[9] = 0x50;
    out[10] = 0; out[11] = 14;
    out[12] = sequence; out[13] = physical;
    out[14] = (uint8_t)port_address; out[15] = (uint8_t)(port_address >> 8);
    out[16] = (uint8_t)(length >> 8); out[17] = (uint8_t)length;
    memcpy(out + 18, frame + 1, slots);
    if (length != slots) out[18 + slots] = 0;
    return 18 + length;
}
