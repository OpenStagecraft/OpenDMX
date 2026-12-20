#ifndef ODN_LIGHTING_DEFAULTS_H
#define ODN_LIGHTING_DEFAULTS_H
/* Override in PlatformIO build flags. Values: 0 disabled, 1 Art-Net, 2 sACN. */
#ifndef ODN_PORT0_PROTOCOL
#define ODN_PORT0_PROTOCOL 1
#endif
#ifndef ODN_PORT0_UNIVERSE
#define ODN_PORT0_UNIVERSE 0
#endif
#ifndef ODN_PORT1_PROTOCOL
#define ODN_PORT1_PROTOCOL 1
#endif
#ifndef ODN_PORT1_UNIVERSE
#define ODN_PORT1_UNIVERSE 1
#endif
#ifndef ODN_PORT0_ARTNET_LTP
#define ODN_PORT0_ARTNET_LTP 0
#endif
#ifndef ODN_PORT1_ARTNET_LTP
#define ODN_PORT1_ARTNET_LTP 0
#endif
#ifndef ODN_PORT0_BLACKOUT_ON_LOSS
#define ODN_PORT0_BLACKOUT_ON_LOSS 0
#endif
#ifndef ODN_PORT1_BLACKOUT_ON_LOSS
#define ODN_PORT1_BLACKOUT_ON_LOSS 0
#endif
#ifndef ODN_PORT0_LOSS_TIMEOUT_MS
#define ODN_PORT0_LOSS_TIMEOUT_MS 2500
#endif
#ifndef ODN_PORT1_LOSS_TIMEOUT_MS
#define ODN_PORT1_LOSS_TIMEOUT_MS 2500
#endif
#define ODN_DEFAULT_VALID(protocol, universe) \
    ((protocol) >= 0 && (protocol) <= 2 && (universe) >= 0 && (universe) <= 65535 && \
     ((protocol) == 0 || ((protocol) == 1 && (universe) <= 32767) || \
      ((protocol) == 2 && (universe) >= 1 && (universe) <= 63999)))
_Static_assert(ODN_DEFAULT_VALID(ODN_PORT0_PROTOCOL, ODN_PORT0_UNIVERSE), "invalid port 0 default");
_Static_assert(ODN_DEFAULT_VALID(ODN_PORT1_PROTOCOL, ODN_PORT1_UNIVERSE), "invalid port 1 default");
_Static_assert(ODN_PORT0_ARTNET_LTP == 0 || ODN_PORT0_ARTNET_LTP == 1, "invalid port 0 merge mode");
_Static_assert(ODN_PORT1_ARTNET_LTP == 0 || ODN_PORT1_ARTNET_LTP == 1, "invalid port 1 merge mode");
_Static_assert(ODN_PORT0_BLACKOUT_ON_LOSS == 0 || ODN_PORT0_BLACKOUT_ON_LOSS == 1, "invalid port 0 loss mode");
_Static_assert(ODN_PORT1_BLACKOUT_ON_LOSS == 0 || ODN_PORT1_BLACKOUT_ON_LOSS == 1, "invalid port 1 loss mode");
_Static_assert(ODN_PORT0_LOSS_TIMEOUT_MS >= 100 && ODN_PORT0_LOSS_TIMEOUT_MS <= 86400000, "invalid port 0 loss timeout");
_Static_assert(ODN_PORT1_LOSS_TIMEOUT_MS >= 100 && ODN_PORT1_LOSS_TIMEOUT_MS <= 86400000, "invalid port 1 loss timeout");
#undef ODN_DEFAULT_VALID
#endif
