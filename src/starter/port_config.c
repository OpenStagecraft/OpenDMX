#include "port_config.h"

bool odn_port_config_valid(const struct odn_port_config *p)
{
    if (!p || (unsigned)p->direction > ODN_PORT_OUTPUT || (unsigned)p->protocol > ODN_PORT_SACN ||
        (unsigned)p->merge > ODN_PORT_LTP || (unsigned)p->loss > ODN_PORT_SCENE ||
        (unsigned)p->switch_action > ODN_SWITCH_LOCK ||
        p->slots < 1 || p->slots > 512 || p->refresh_us < 25000 || p->refresh_us > 1000000 ||
        p->loss_timeout_ms < 100 || p->loss_timeout_ms > 86400000)
        return false;
    if (p->protocol == ODN_PORT_ARTNET) return p->universe <= 32767;
    return p->universe >= 1 && p->universe <= 63999;
}
bool odn_port_configs_valid(const struct odn_port_config *ports, size_t count, size_t board_port_count)
{
    if (!ports || board_port_count < 1 || board_port_count > 4 || count != board_port_count) return false;
    for (size_t i = 0; i < count; ++i) if (!odn_port_config_valid(&ports[i])) return false;
    return true;
}
bool odn_port_config_supported(const struct odn_port_config *p, const struct odn_port_capabilities *cap)
{
    if (!cap || !odn_port_config_valid(p)) return false;
    if (!p->enabled) return true;
    return (p->direction == ODN_PORT_INPUT ? cap->input : cap->output) &&
           (p->protocol == ODN_PORT_ARTNET ? cap->artnet : cap->sacn) &&
           (p->merge != ODN_PORT_LTP || cap->ltp);
}
