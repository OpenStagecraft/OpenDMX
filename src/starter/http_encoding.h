#ifndef ODN_HTTP_ENCODING_H
#define ODN_HTTP_ENCODING_H
#include <stddef.h>
/* Return an alternate URI when a static web asset cannot be represented. */
const char *odn_http_encoding_uri(const char *uri, const char *headers, size_t length);
#endif
