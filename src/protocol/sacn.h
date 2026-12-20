#ifndef ODN_SACN_H
#define ODN_SACN_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
struct odn_sacn_data {
    const uint8_t *cid, *source_name, *values;
    uint16_t universe, synchronization_address, value_count;
    uint8_t priority, sequence, options;
};
/* All views are borrowed and valid while the packet remains unchanged. */
bool odn_sacn_parse(const uint8_t *packet, size_t length, struct odn_sacn_data *out);
/* Encode unsynchronized data, including the DMX start code. CID must be a
 * stable nonzero source identifier; source_name must fit in 63 bytes. */
size_t odn_sacn_encode(uint8_t *out, size_t capacity, const uint8_t cid[16],
                       const char *source_name, uint16_t universe, uint8_t priority,
                       uint8_t sequence, const uint8_t *frame, size_t frame_length);
#endif
