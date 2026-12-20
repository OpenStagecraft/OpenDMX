/* Compile lwIP's bundled PolarSSL implementation for UUIDv5 identity generation.
 * PPP remains disabled in all other translation units. */
#define PPP_SUPPORT 1
#define LWIP_INCLUDED_POLARSSL_SHA1 1
#include <netif/ppp/polarssl/sha1.c>
