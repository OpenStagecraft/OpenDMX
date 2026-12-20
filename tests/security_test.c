#include "security.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    uint8_t salt[ODN_SECURITY_SALT_SIZE], key[ODN_SECURITY_KEY_SIZE], bad[ODN_SECURITY_KEY_SIZE];
    for (unsigned i = 0; i < sizeof salt; ++i) salt[i] = (uint8_t)(i + 1);
    for (unsigned i = 0; i < sizeof key; ++i) key[i] = (uint8_t)(i + 1);
    memcpy(bad, key, sizeof bad); bad[31] ^= 1;
    struct odn_security_config config = {0};
    assert(odn_security_valid(&config) && !odn_security_check(&config, key));
    assert(odn_security_create(&config, salt, key) && odn_security_valid(&config));
    assert(odn_security_check(&config, key) && !odn_security_check(&config, bad));
    config.salt[0] ^= 1; assert(!odn_security_check(&config, key));
    puts("web security verifier checks passed");
}
