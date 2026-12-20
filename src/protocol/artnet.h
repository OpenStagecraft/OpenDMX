#ifndef ODN_ARTNET_H
#define ODN_ARTNET_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The data view is valid only while the input packet remains unchanged. */
struct odn_artdmx {
    uint16_t port_address;
    uint16_t length;
    uint8_t sequence;
    uint8_t physical;
    const uint8_t *data;
};
bool odn_artdmx_parse(const uint8_t *packet, size_t size, struct odn_artdmx *out);
/* Encode a null-start-code DMX frame. An odd number of slots is zero-padded
 * to ArtDmx's even minimum length. Returns the packet length, or zero. */
size_t odn_artdmx_encode(uint8_t *out, size_t capacity, uint16_t port_address,
                         uint8_t sequence, uint8_t physical,
                         const uint8_t *frame, size_t frame_length);
struct odn_artpoll {
    uint8_t flags, diagnostic_priority;
    uint16_t target_top, target_bottom;
};
bool odn_artpoll_parse(const uint8_t *packet, size_t size, struct odn_artpoll *out);

enum { ODN_ARTPOLL_REPLY_SIZE = 239, ODN_ARTNET_MAX_PORTS = 4 };
struct odn_artnet_advertisement {
    uint8_t ip[4], mac[6];
    const char *name;
    uint16_t universes[ODN_ARTNET_MAX_PORTS];
    uint8_t good_output[ODN_ARTNET_MAX_PORTS];
    uint8_t good_input[ODN_ARTNET_MAX_PORTS];
    bool input[ODN_ARTNET_MAX_PORTS];
    uint8_t output_count, bind_index;
    bool dhcp_configured;
    uint16_t reply_counter;
};
/* Ports in a single reply must share the same Net and Sub-Net. */
bool odn_artpoll_reply_build(uint8_t *out, size_t size, const struct odn_artnet_advertisement *node);
bool odn_artpoll_matches(const struct odn_artpoll *, const struct odn_artnet_advertisement *);
#endif
