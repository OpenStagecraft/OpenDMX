#ifndef ODN_PORT_CONFIG_CODEC_H
#define ODN_PORT_CONFIG_CODEC_H
#include "port_config.h"
enum { ODN_PORT_CONFIG_CODEC_VERSION = 2, ODN_PORT_CONFIG_WIRE_SIZE = 22, ODN_PORT_CONFIG_MAX_PORTS = 4 };
/* Explicit little-endian format; 2-byte version/count header, then 22 bytes per port. */
size_t odn_port_configs_encode(uint8_t *out, size_t capacity, const struct odn_port_config *ports, size_t count);
bool odn_port_configs_decode(struct odn_port_config *out, size_t count, const uint8_t *data, size_t length);
#endif
