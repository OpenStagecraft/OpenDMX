#include "security.h"
#include <mbedtls/constant_time.h>
#include <mbedtls/platform_util.h>
#include <mbedtls/sha256.h>
#include <string.h>

static bool any_nonzero(const uint8_t *bytes, size_t length)
{ uint8_t value = 0; for (size_t i = 0; i < length; ++i) value |= bytes[i]; return value != 0; }

bool odn_security_valid(const struct odn_security_config *config)
{
    if (!config || config->enabled > 1 || config->reserved[0] || config->reserved[1]) return false;
    if (!config->enabled)
        return !config->scheme && !any_nonzero(config->salt, sizeof config->salt) &&
               !any_nonzero(config->verifier, sizeof config->verifier);
    return config->scheme == ODN_SECURITY_SCHEME && any_nonzero(config->salt, sizeof config->salt) &&
           any_nonzero(config->verifier, sizeof config->verifier);
}
static bool verifier_for(const uint8_t salt[ODN_SECURITY_SALT_SIZE],
                         const uint8_t key[ODN_SECURITY_KEY_SIZE], uint8_t out[ODN_SECURITY_KEY_SIZE])
{
    static const uint8_t domain[] = "OpenDMXNode-auth-v1";
    uint8_t input[sizeof domain - 1 + ODN_SECURITY_SALT_SIZE + ODN_SECURITY_KEY_SIZE];
    memcpy(input, domain, sizeof domain - 1);
    memcpy(input + sizeof domain - 1, salt, ODN_SECURITY_SALT_SIZE);
    memcpy(input + sizeof domain - 1 + ODN_SECURITY_SALT_SIZE, key, ODN_SECURITY_KEY_SIZE);
    int result = mbedtls_sha256(input, sizeof input, out, 0);
    mbedtls_platform_zeroize(input, sizeof input);
    return result == 0;
}
bool odn_security_create(struct odn_security_config *config,
                         const uint8_t salt[ODN_SECURITY_SALT_SIZE], const uint8_t key[ODN_SECURITY_KEY_SIZE])
{
    if (!config || !salt || !key || !any_nonzero(salt, ODN_SECURITY_SALT_SIZE) ||
        !any_nonzero(key, ODN_SECURITY_KEY_SIZE)) return false;
    struct odn_security_config result = { .enabled = 1, .scheme = ODN_SECURITY_SCHEME };
    memcpy(result.salt, salt, sizeof result.salt);
    if (!verifier_for(salt, key, result.verifier) || !odn_security_valid(&result)) return false;
    *config = result;
    return true;
}
bool odn_security_check(const struct odn_security_config *config, const uint8_t key[ODN_SECURITY_KEY_SIZE])
{
    if (!config || !key || !config->enabled || !odn_security_valid(config)) return false;
    uint8_t calculated[ODN_SECURITY_KEY_SIZE];
    if (!verifier_for(config->salt, key, calculated)) return false;
    bool match = mbedtls_ct_memcmp(config->verifier, calculated, sizeof calculated) == 0;
    mbedtls_platform_zeroize(calculated, sizeof calculated);
    return match;
}
