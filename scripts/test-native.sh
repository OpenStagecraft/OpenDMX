#!/bin/sh
set -eu

test_dir=$(mktemp -d "${TMPDIR:-/tmp}/opendmx-tests.XXXXXX")
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM
cc=${CC:-cc}
test_model=${ODN_MODEL:-$(python3 scripts/model.py default)}
board_header=$(python3 scripts/model.py get "$test_model" board_header)
board_id=$(python3 scripts/model.py get "$test_model" board_id)
flags="-std=c11 -Wall -Wextra -Werror -DODN_BOARD_HEADER=\"$board_header\" -DODN_BOARD_ID=$board_id"
base_flags='-std=c11 -Wall -Wextra -Werror'

python3 tests/model_tooling_test.py
$cc $flags -Itests/stubs -Iinclude tests/board_profile_test.c -o "$test_dir/board-profile"
$cc $flags -Itests/stubs -Iinclude -Isrc/starter tests/identify_test.c src/starter/identify.c -o "$test_dir/identify"
if $cc $base_flags -Itests/stubs -Iinclude '-DODN_BOARD_HEADER="boards/unsupported_four.h"' tests/board_profile_test.c -o "$test_dir/unsupported-board" 2>"$test_dir/unsupported-board.log"; then
    echo "unsupported four-port board unexpectedly compiled" >&2; exit 1
fi
grep -q "Only two-port board profiles" "$test_dir/unsupported-board.log"
$cc $flags -Isrc/network tests/c_heap_test.c src/network/c_heap.c src/network/heap_bounds.c -o "$test_dir/c-heap"
$cc $flags -Isrc/network tests/heap_bounds_test.c src/network/heap_bounds.c -o "$test_dir/heap-bounds"
$cc $flags -Isrc/dmx tests/event_tx_test.c src/dmx/event_tx.c -o "$test_dir/event"
$cc $flags -Isrc/dmx tests/refresh_test.c src/dmx/refresh.c -o "$test_dir/refresh"
$cc $flags -Isrc/dmx tests/refresh_engine_test.c src/dmx/refresh.c src/dmx/event_tx.c -o "$test_dir/refresh-engine"
$cc $flags -Isrc/dmx tests/output_test.c src/dmx/output.c src/dmx/refresh.c src/dmx/event_tx.c -o "$test_dir/output"
$cc $flags -Isrc/dmx tests/dual_output_test.c src/dmx/output.c src/dmx/refresh.c src/dmx/event_tx.c -o "$test_dir/dual-output"
$cc $flags -Itests/stubs -Iinclude -Isrc/dmx -Isrc/starter tests/starter_lighting_test.c src/starter/lighting.c src/dmx/output.c src/dmx/refresh.c -o "$test_dir/starter-lighting"
$cc $flags -Iinclude -Isrc/protocol tests/artnet_test.c src/protocol/artnet.c -o "$test_dir/artnet"
$cc $flags -Iinclude -Isrc/protocol tests/artnet_encode_test.c src/protocol/artnet_encode.c src/protocol/artnet.c -o "$test_dir/artnet-encode"
$cc $flags -Isrc/starter tests/network_address_test.c src/starter/network_address.c -o "$test_dir/network-address"
$cc $flags -Isrc/starter -Isrc/protocol tests/input_forward_test.c src/starter/input_forward.c src/protocol/artnet_encode.c src/protocol/artnet.c src/protocol/sacn_encode.c src/protocol/sacn.c -Iinclude -o "$test_dir/input-forward"
$cc $flags -Isrc/network tests/phy_reset_test.c src/network/phy_reset.c -o "$test_dir/phy-reset"
$cc $flags -Isrc/protocol tests/artnet_route_test.c src/protocol/artnet_route.c -o "$test_dir/artnet-route"
$cc $flags -Isrc/protocol tests/artnet_sources_test.c src/protocol/artnet_sources.c -o "$test_dir/artnet-sources"
$cc $flags -Isrc/protocol tests/sacn_test.c src/protocol/sacn.c -o "$test_dir/sacn"
$cc $flags -Isrc/protocol tests/sacn_encode_test.c src/protocol/sacn_encode.c src/protocol/sacn.c -o "$test_dir/sacn-encode"
$cc $flags -Isrc/protocol tests/sacn_sources_test.c src/protocol/sacn_sources.c -o "$test_dir/sacn-sources"
$cc $flags -Isrc/starter tests/port_config_test.c src/starter/port_config.c -o "$test_dir/port-config"
$cc $flags -Isrc/starter tests/direction_test.c src/starter/direction.c -o "$test_dir/direction"
$cc $flags -Isrc/starter tests/port_config_codec_test.c src/starter/port_config.c src/starter/port_config_codec.c -o "$test_dir/port-codec"
$cc $flags -Isrc/starter tests/switch_debounce_test.c src/starter/switch_debounce.c -o "$test_dir/switch-debounce"
$cc $flags -Itests/stubs -Iinclude -Isrc/starter tests/switches_test.c src/starter/switches.c src/starter/switch_debounce.c -o "$test_dir/switches"
mbed_flags='-DMBEDTLS_CONFIG_FILE="odn_mbedtls_config.h" -Ithird_party/mbedtls/include -Ithird_party/mbedtls/library'
mbed_sources='src/starter/security.c third_party/mbedtls/library/sha256.c third_party/mbedtls/library/platform_util.c third_party/mbedtls/library/constant_time.c'
$cc $flags $mbed_flags -Iinclude -Isrc/starter tests/security_test.c $mbed_sources -o "$test_dir/security"
$cc $flags $mbed_flags -ffunction-sections -fdata-sections -Wno-int-to-pointer-cast -Itests/stubs -Iinclude -Isrc/starter tests/config_capacity_test.c -Wl,--gc-sections -o "$test_dir/config-capacity"
$cc $flags $mbed_flags -Wno-int-to-pointer-cast -Itests/stubs -Iinclude -Isrc/starter tests/config_persistence_test.c src/starter/config.c src/starter/port_config.c src/starter/port_config_codec.c $mbed_sources -o "$test_dir/config-persistence"
$cc $flags -Wno-int-to-pointer-cast -Itests/stubs -Iinclude -Isrc/bootloader tests/bootloader_install_test.c src/bootloader/install.c -o "$test_dir/bootloader-install"
$cc $flags -Isrc/dmx tests/rx_engine_test.c src/dmx/rx_engine.c -o "$test_dir/rx"
$cc $flags -Isrc/dmx tests/rx_uart_events_test.c src/dmx/rx_uart_events.c -o "$test_dir/rx-uart-events"
$cc $flags -DODN_DEBUG -Isrc/dmx tests/rx_uart_events_test.c src/dmx/rx_uart_events.c -o "$test_dir/rx-uart-debug"
for test in board-profile identify c-heap heap-bounds event refresh refresh-engine output dual-output starter-lighting artnet artnet-encode network-address input-forward phy-reset artnet-route artnet-sources sacn sacn-encode sacn-sources port-config direction port-codec switch-debounce switches security config-capacity config-persistence bootloader-install rx rx-uart-events rx-uart-debug; do
    "$test_dir/$test"
done
