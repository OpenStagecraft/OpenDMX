#include "http_encoding.h"
#include <stdbool.h>
#include <string.h>

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; }
static bool equal(const char *p, size_t n, const char *s)
{
    size_t i = 0;
    while (i < n && s[i] && lower((unsigned char)p[i]) == s[i]) ++i;
    return i == n && !s[i];
}
static bool ws(char c) { return c == ' ' || c == '\t'; }
static bool asset(const char *uri)
{
    static const char *const paths[] = {"/", "/index.html", "/ports.html", "/scenes.html",
        "/network.html", "/diagnostics.html", "/security.html", "/maintenance.html", "/crypto.js"};
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; ++i)
        if (!strncmp(uri, paths[i], strlen(paths[i])) &&
            (uri[strlen(paths[i])] == '\0' || uri[strlen(paths[i])] == '?')) return true;
    return false;
}
/* Conservative quality parser: malformed parameters do not authorize gzip. */
static bool quality(const char *p, const char *end)
{
    while (p < end && ws(*p)) ++p;
    if (p == end) return true;
    if (*p++ != ';') return false;
    while (p < end && ws(*p)) ++p;
    if (p == end || lower((unsigned char)*p++) != 'q') return false;
    while (p < end && ws(*p)) ++p;
    if (p == end || *p++ != '=') return false;
    while (p < end && ws(*p)) ++p;
    if (p == end || (*p != '0' && *p != '1')) return false;
    bool one = *p++ == '1', positive = one;
    if (p < end && *p == '.') {
        ++p;
        int digits = 0;
        while (p < end && *p >= '0' && *p <= '9') {
            if (++digits > 3 || (one && *p != '0')) return false;
            if (*p != '0') positive = true;
            ++p;
        }
    }
    while (p < end && ws(*p)) ++p;
    return p == end && positive;
}
const char *odn_http_encoding_uri(const char *uri, const char *headers, size_t length)
{
    if (!asset(uri)) return uri;
    const char *p = headers, *end = headers + length;
    bool found = false, gzip_seen = false, gzip_ok = false, wildcard_seen = false, wildcard_ok = false;
    while (p < end) {
        const char *line = p;
        while (p < end && *p != '\r' && *p != '\n') ++p;
        const char *line_end = p;
        if (p < end && *p == '\r') ++p;
        if (p < end && *p == '\n') ++p;
        if (line == line_end) break;
        const char *colon = line;
        while (colon < line_end && *colon != ':') ++colon;
        if (colon == line_end || !equal(line, (size_t)(colon-line), "accept-encoding")) continue;
        found = true;
        const char *v = colon + 1;
        while (v < line_end) {
            while (v < line_end && (ws(*v) || *v == ',')) ++v;
            const char *token = v;
            while (v < line_end && *v != ',' && *v != ';' && !ws(*v)) ++v;
            const char *token_end = v;
            while (v < line_end && *v != ',') ++v;
            bool ok = quality(token_end, v);
            if (equal(token, (size_t)(token_end-token), "gzip")) { gzip_seen = true; gzip_ok |= ok; }
            if (equal(token, (size_t)(token_end-token), "*")) { wildcard_seen = true; wildcard_ok |= ok; }
        }
    }
    if (!found || (gzip_seen ? gzip_ok : wildcard_seen && wildcard_ok)) return uri;
    return "/odn-encoding-unsupported";
}
