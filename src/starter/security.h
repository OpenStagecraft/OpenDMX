#ifndef ODN_SECURITY_H
#define ODN_SECURITY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { ODN_SECURITY_SALT_SIZE = 16, ODN_SECURITY_KEY_SIZE = 32,
       ODN_SECURITY_ITERATIONS = 600000, ODN_SECURITY_SCHEME = 1 };
struct odn_security_config {
    uint8_t enabled, scheme, reserved[2];
    uint8_t salt[ODN_SECURITY_SALT_SIZE], verifier[ODN_SECURITY_KEY_SIZE];
};
/* The browser derives a password-equivalent key; only a verifier is stored. */
bool odn_security_valid(const struct odn_security_config *config);
bool odn_security_create(struct odn_security_config *config,
                         const uint8_t salt[ODN_SECURITY_SALT_SIZE], const uint8_t key[ODN_SECURITY_KEY_SIZE]);
bool odn_security_check(const struct odn_security_config *config, const uint8_t key[ODN_SECURITY_KEY_SIZE]);
#endif
