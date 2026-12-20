#ifndef ODN_PORT_CONFIG_H
#define ODN_PORT_CONFIG_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum odn_port_direction { ODN_PORT_INPUT, ODN_PORT_OUTPUT };
enum odn_port_protocol { ODN_PORT_ARTNET, ODN_PORT_SACN };
enum odn_port_merge { ODN_PORT_HTP, ODN_PORT_LTP };
enum odn_port_loss { ODN_PORT_HOLD, ODN_PORT_BLACKOUT, ODN_PORT_SCENE };
enum odn_switch_action {
    ODN_SWITCH_NONE, ODN_SWITCH_INPUT, ODN_SWITCH_OUTPUT, ODN_SWITCH_BLACKOUT,
    ODN_SWITCH_TEST, ODN_SWITCH_SCENE, ODN_SWITCH_IDENTIFY, ODN_SWITCH_LOCK
};
struct odn_port_config {
    bool enabled;
    enum odn_port_direction direction;
    enum odn_port_protocol protocol;
    enum odn_port_merge merge;
    enum odn_port_loss loss;
    enum odn_switch_action switch_action;
    uint16_t universe, slots;
    uint32_t refresh_us, loss_timeout_ms, input_destination;
};
struct odn_port_capabilities { bool input, output, artnet, sacn, ltp; };
/* Model validation only; it does not assert hardware or protocol capabilities. */
bool odn_port_config_valid(const struct odn_port_config *);
bool odn_port_config_supported(const struct odn_port_config *, const struct odn_port_capabilities *);
bool odn_port_configs_valid(const struct odn_port_config *, size_t count, size_t board_port_count);
#endif
