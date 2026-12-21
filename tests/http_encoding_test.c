#include "http_encoding.h"
#include <assert.h>
#include <stdbool.h>
#include <string.h>

static void check(const char *uri, const char *headers, bool accepted)
{
    const char *result = odn_http_encoding_uri(uri, headers, strlen(headers));
    assert((strcmp(result, "/odn-encoding-unsupported") != 0) == accepted);
}
int main(void)
{
    check("/", "Host: node\r\n\r\n", true);
    check("/index.html", "Accept-Encoding: gzip, deflate, br\r\n\r\n", true);
    check("/crypto.js", "aCcEpT-EnCoDiNg: br, GZIP;q=0.1\r\n\r\n", true);
    check("/ports.html?test=1", "Accept-Encoding: identity\r\n\r\n", false);
    check("/", "Accept-Encoding:\r\n\r\n", false);
    check("/", "Accept-Encoding: *;q=1, gzip;q=0\r\n\r\n", false);
    check("/", "Accept-Encoding: gzip;q=0.000, *;q=1\r\n\r\n", false);
    check("/", "Accept-Encoding: br, *;q=0.1\r\n\r\n", true);
    check("/", "Accept-Encoding: gzip;q=1.001\r\n\r\n", false);
    check("/", "Accept-Encoding: gzip;q=bogus\r\n\r\n", false);
    check("/", "Accept-Encoding: br\r\nAccept-Encoding: gzip\r\n\r\n", true);
    check("/", "Accept-Encoding: gzip;q=0\r\n\r\nAccept-Encoding: gzip\r\n", false);
    check("/api/status", "Accept-Encoding: identity\r\n\r\n", true);
    check("/unknown", "Accept-Encoding: identity\r\n\r\n", true);
    return 0;
}
