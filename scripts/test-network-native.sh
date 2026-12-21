#!/bin/sh
set -eu
test_model=${ODN_MODEL:-$(python3 scripts/model.py default)}
test_pio_env=$(python3 scripts/model.py get "$test_model" app_env)
lwip_dependency=$(python3 scripts/model.py get "$test_model" lwip_dependency)
board_header=$(python3 scripts/model.py get "$test_model" board_header)
board_id=$(python3 scripts/model.py get "$test_model" board_id)
model_flags="-DODN_BOARD_HEADER=\"$board_header\" -DODN_BOARD_ID=$board_id"
test_dir=$(mktemp -d "${TMPDIR:-/tmp}/opendmx-net-tests.XXXXXX")
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM
${CC:-cc} $model_flags -std=c11 -Wall -Wextra -Werror \
    -Itests/stubs -Isrc/network -I.pio/libdeps/${test_pio_env}/${lwip_dependency}/src/include \
    tests/network_change_test.c src/network/network_change.c -o "$test_dir/network-change"
"$test_dir/network-change"
${CC:-cc} $model_flags -std=c11 -Wall -Wextra -Werror \
    -Itests/stubs -Iinclude -Isrc/starter -Isrc/network -Isrc/protocol -Isrc/dmx \
    -I.pio/libdeps/${test_pio_env}/${lwip_dependency}/src/include \
    tests/starter_input_test.c src/starter/input.c src/starter/direction.c src/starter/input_forward.c src/protocol/artnet_encode.c \
    src/protocol/artnet.c src/protocol/sacn_encode.c src/protocol/sacn.c -o "$test_dir/starter-input"
"$test_dir/starter-input"
${CC:-cc} $model_flags -std=c11 -Wall -Wextra -Werror \
    -Iinclude -Isrc/network -Isrc/protocol -I.pio/libdeps/${test_pio_env}/${lwip_dependency}/src/include \
    tests/artnet_udp_test.c src/network/artnet_udp.c src/protocol/artnet.c -o "$test_dir/artnet-udp"
"$test_dir/artnet-udp"
${CC:-cc} $model_flags -std=c11 -Wall -Wextra -Werror \
    -Iinclude -Isrc/network -Isrc/protocol -I.pio/libdeps/${test_pio_env}/${lwip_dependency}/src/include \
    tests/artnet_discovery_test.c src/network/artnet_discovery.c src/protocol/artnet.c src/protocol/artnet_route.c -o "$test_dir/discovery"
"$test_dir/discovery"
${CC:-cc} $model_flags -std=c11 -Wall -Wextra -Werror \
    -Itests/stubs -Iinclude -Isrc/starter -Isrc/network -Isrc/protocol \
    -I.pio/libdeps/${test_pio_env}/${lwip_dependency}/src/include \
    tests/starter_artnet_router_test.c src/starter/artnet_router.c src/protocol/artnet_route.c src/protocol/artnet_sources.c -o "$test_dir/router"
"$test_dir/router"
${CC:-cc} $model_flags -std=c11 -Wall -Wextra -Werror \
    -Isrc/network -Isrc/protocol -I.pio/libdeps/${test_pio_env}/${lwip_dependency}/src/include \
    tests/sacn_udp_test.c src/network/sacn_udp.c src/protocol/sacn.c -o "$test_dir/sacn-udp"
"$test_dir/sacn-udp"
${CC:-cc} $model_flags -std=c11 -Wall -Wextra -Werror \
    -Itests/stubs -Iinclude -Isrc/starter -Isrc/network -Isrc/protocol \
    -I.pio/libdeps/${test_pio_env}/${lwip_dependency}/src/include \
    tests/starter_sacn_router_test.c src/starter/sacn_router.c src/starter/artnet_router.c src/protocol/artnet_route.c src/protocol/artnet_sources.c src/protocol/sacn_sources.c -o "$test_dir/mixed-router"
"$test_dir/mixed-router"
${CC:-cc} $model_flags -std=c11 -Wall -Wextra -Werror \
    -Itests/stubs -Iinclude -Isrc/starter -Isrc/network -Isrc/protocol \
    -I.pio/libdeps/${test_pio_env}/${lwip_dependency}/src/include \
    tests/sacn_priority_integration_test.c src/starter/sacn_router.c src/protocol/sacn_sources.c -o "$test_dir/sacn-priority"
"$test_dir/sacn-priority"
lwip_src=.pio/libdeps/${test_pio_env}/${lwip_dependency}/src
for defaults in standard mixed; do
    extra_flags=
    if [ "$defaults" = mixed ]; then extra_flags='-DODN_PORT1_PROTOCOL=2 -DODN_PORT1_UNIVERSE=1'; fi
    ${CC:-cc} $model_flags -std=c11 -Wall -Wextra -Werror -DMEM_ALIGNMENT=8 $extra_flags \
        -Itests/stubs -Iinclude -Isrc/starter -Isrc/network -Isrc/protocol -Isrc/dmx -I"$lwip_src/include" \
        tests/lwip_phase0_test.c src/network/artnet_udp.c src/network/artnet_discovery.c src/network/sacn_udp.c \
        src/protocol/artnet.c src/protocol/artnet_route.c src/protocol/artnet_sources.c src/protocol/sacn.c src/protocol/sacn_sources.c \
        src/starter/artnet_router.c src/starter/sacn_router.c src/starter/lighting.c \
        src/dmx/event_tx.c src/dmx/output.c src/dmx/refresh.c "$lwip_src"/core/*.c \
        "$lwip_src"/core/ipv4/*.c "$lwip_src"/netif/ethernet.c -o "$test_dir/lwip-$defaults"
    "$test_dir/lwip-$defaults"
done
