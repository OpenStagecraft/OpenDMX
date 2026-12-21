#include "port_config_codec.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    struct odn_port_config ports[2] = {
        {.enabled=true,.direction=ODN_PORT_OUTPUT,.protocol=ODN_PORT_ARTNET,.merge=ODN_PORT_HTP,.loss=ODN_PORT_HOLD,
         .universe=0x1234,.slots=512,.refresh_us=25000,.loss_timeout_ms=2500,.input_destination=0x0a010203,.switch_action=ODN_SWITCH_IDENTIFY},
        {.enabled=false,.direction=ODN_PORT_INPUT,.protocol=ODN_PORT_SACN,.merge=ODN_PORT_LTP,.loss=ODN_PORT_BLACKOUT,
         .universe=63999,.slots=1,.refresh_us=1000000,.loss_timeout_ms=86400000}
    };
    uint8_t bytes[46]; struct odn_port_config decoded[2] = {0};
    assert(!odn_port_configs_encode(bytes, sizeof bytes - 1, ports, 2));
    assert(odn_port_configs_encode(bytes, sizeof bytes, ports, 2) == sizeof bytes);
    assert(bytes[0] == 2 && bytes[1] == 2 && bytes[8] == 0x34 && bytes[9] == 0x12);
    assert(bytes[20] == 3 && bytes[21] == 2 && bytes[22] == 1 && bytes[23] == 10);
    assert(odn_port_configs_decode(decoded, 2, bytes, sizeof bytes));
    assert(decoded[0].universe == 0x1234 && decoded[0].slots == 512 && decoded[0].input_destination == 0x0a010203);
    assert(decoded[0].switch_action == ODN_SWITCH_IDENTIFY);
    assert(!decoded[1].enabled && decoded[1].universe == 63999 && decoded[1].loss_timeout_ms == 86400000);
    for (size_t length = 0; length < sizeof bytes; ++length) assert(!odn_port_configs_decode(decoded, 2, bytes, length));
    bytes[2] = 2; assert(!odn_port_configs_decode(decoded, 2, bytes, sizeof bytes)); bytes[2] = 1;
    bytes[7] = 99; assert(!odn_port_configs_decode(decoded, 2, bytes, sizeof bytes)); bytes[7] = 0;
    bytes[0] = 1; assert(odn_port_configs_decode(decoded, 2, bytes, sizeof bytes));
    assert(decoded[0].switch_action == ODN_SWITCH_NONE);
    bytes[7] = 1; assert(!odn_port_configs_decode(decoded, 2, bytes, sizeof bytes)); bytes[7] = 0; bytes[0] = 2;
    bytes[4] = 9; assert(!odn_port_configs_decode(decoded, 2, bytes, sizeof bytes));
    assert(decoded[0].universe == 0x1234 && decoded[1].universe == 63999);

    /* The codec is independent of the currently supported board port count. */
    struct odn_port_config four[4], result[4] = {0};
    for (unsigned i = 0; i < 4; ++i) {
        four[i] = ports[0];
        four[i].universe = (uint16_t)(i * 100 + 1);
        four[i].slots = (uint16_t)(512 - i);
        four[i].input_destination += i;
    }
    uint8_t four_bytes[2 + 4 * ODN_PORT_CONFIG_WIRE_SIZE];
    assert(odn_port_configs_encode(four_bytes, sizeof four_bytes, four, 4) == sizeof four_bytes);
    assert(four_bytes[1] == 4);
    assert(odn_port_configs_decode(result, 4, four_bytes, sizeof four_bytes));
    for (unsigned i = 0; i < 4; ++i) {
        assert(result[i].universe == four[i].universe && result[i].slots == four[i].slots);
        assert(result[i].input_destination == four[i].input_destination);
    }
    assert(!odn_port_configs_decode(result, 2, four_bytes, sizeof four_bytes));
    assert(!odn_port_configs_encode(four_bytes, sizeof four_bytes, four, 5));
    puts("port configuration codec checks passed");
}
