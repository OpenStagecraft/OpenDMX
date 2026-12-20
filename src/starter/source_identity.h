#ifndef ODN_SOURCE_IDENTITY_H
#define ODN_SOURCE_IDENTITY_H
#include <stdint.h>
/* Stable RFC 4122 UUIDv5 for the MCU's three unique-ID words. */
void odn_source_identity(const uint32_t words[3], uint8_t cid[16]);
#endif
