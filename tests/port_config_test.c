#include "port_config.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    struct odn_port_config p[2] = {
        {.enabled = true, .direction = ODN_PORT_OUTPUT, .protocol = ODN_PORT_ARTNET,
         .merge = ODN_PORT_HTP, .loss = ODN_PORT_HOLD, .universe = 0, .slots = 512, .refresh_us = 25000, .loss_timeout_ms = 2500},
        {.enabled = false, .direction = ODN_PORT_INPUT, .protocol = ODN_PORT_SACN,
         .merge = ODN_PORT_LTP, .loss = ODN_PORT_BLACKOUT, .universe = 63999, .slots = 1, .refresh_us = 1000000, .loss_timeout_ms = 86400000}
    };
    assert(odn_port_configs_valid(p, 2, 2));
    struct odn_port_capabilities cap = {.output = true, .artnet = true};
    assert(odn_port_config_supported(&p[0], &cap));
    assert(odn_port_config_supported(&p[1], &cap)); /* disabled, but structurally valid */
    p[1].enabled = true; assert(!odn_port_config_supported(&p[1], &cap)); p[1].enabled = false;
    p[0].merge = ODN_PORT_LTP; assert(!odn_port_config_supported(&p[0], &cap)); p[0].merge = ODN_PORT_HTP;
    assert(!odn_port_configs_valid(p, 1, 2) && !odn_port_configs_valid(p, 2, 5));
    assert(!odn_port_configs_valid(NULL, 2, 2));
    p[0].universe = 32768; assert(!odn_port_config_valid(&p[0])); p[0].universe = 32767;
    p[1].universe = 0; assert(!odn_port_config_valid(&p[1])); p[1].universe = 64000;
    assert(!odn_port_config_valid(&p[1])); p[1].universe = 1;
    p[0].slots = 0; assert(!odn_port_config_valid(&p[0])); p[0].slots = 513;
    assert(!odn_port_config_valid(&p[0])); p[0].slots = 512;
    p[0].refresh_us = 24999; assert(!odn_port_config_valid(&p[0])); p[0].refresh_us = 1000001;
    assert(!odn_port_config_valid(&p[0])); p[0].refresh_us = 25000;
    p[0].loss_timeout_ms = 99; assert(!odn_port_config_valid(&p[0])); p[0].loss_timeout_ms = 2500;
    p[0].direction = (enum odn_port_direction)-1; assert(!odn_port_config_valid(&p[0]));
    p[0].direction = ODN_PORT_OUTPUT; p[0].merge = (enum odn_port_merge)3;
    assert(!odn_port_config_valid(&p[0]));
    puts("port configuration checks passed");
}
