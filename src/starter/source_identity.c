#include "source_identity.h"
#include <string.h>
#define PPP_SUPPORT 1
#define LWIP_INCLUDED_POLARSSL_SHA1 1
#include <netif/ppp/polarssl/sha1.h>

void odn_source_identity(const uint32_t words[3], uint8_t cid[16])
{
    /* RFC 4122 DNS namespace, followed by an application-specific stable name. */
    static const uint8_t dns_namespace[16] = {
        0x6b,0xa7,0xb8,0x10,0x9d,0xad,0x11,0xd1,0x80,0xb4,0x00,0xc0,0x4f,0xd4,0x30,0xc8
    };
    static const char prefix[] = "opendmxnode-stm32f107-";
    static const char hex[] = "0123456789abcdef";
    char name[sizeof prefix - 1 + 24];
    memcpy(name, prefix, sizeof prefix - 1);
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned n = 0; n < 8; ++n)
            name[sizeof prefix - 1 + i * 8 + n] = hex[(words[i] >> (28 - 4*n)) & 15];
    sha1_context ctx; uint8_t hash[20];
    sha1_starts(&ctx); sha1_update(&ctx, dns_namespace, sizeof dns_namespace);
    sha1_update(&ctx, (const unsigned char *)name, sizeof name); sha1_finish(&ctx, hash);
    memcpy(cid, hash, 16); cid[6] = (uint8_t)((cid[6] & 0x0f) | 0x50);
    cid[8] = (uint8_t)((cid[8] & 0x3f) | 0x80);
}
