#!/bin/sh
set -eu
test_pio_env=${ODN_TEST_PIO_ENV:-artnet_dmx2_starter}
test_dir=$(mktemp -d "${TMPDIR:-/tmp}/opendmx-web-tests.XXXXXX")
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM
pio_dir=${PLATFORMIO_CORE_DIR:-$HOME/.platformio}
${CC:-cc} -std=c11 -Wall -Wextra -Werror -DSTM32F1 \
    -DMBEDTLS_CONFIG_FILE='"odn_mbedtls_config.h"' -Ithird_party/mbedtls/include -Ithird_party/mbedtls/library \
    -ffunction-sections -fdata-sections -Iinclude -Isrc/network -Isrc/starter \
    -I"$pio_dir/packages/framework-libopencm3/include" \
    -I.pio/libdeps/${test_pio_env}/STABLE-2_2_1_RELEASE/src/include \
    tests/web_flash_guard_test.c src/starter/web.c src/starter/security.c third_party/mbedtls/library/sha256.c third_party/mbedtls/library/platform_util.c third_party/mbedtls/library/constant_time.c -Wl,--gc-sections -o "$test_dir/web"
"$test_dir/web"
