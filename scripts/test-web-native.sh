#!/bin/sh
set -eu
test_model=${ODN_MODEL:-$(python3 scripts/model.py default)}
test_pio_env=$(python3 scripts/model.py get "$test_model" app_env)
lwip_dependency=$(python3 scripts/model.py get "$test_model" lwip_dependency)
framework=$(python3 scripts/model.py get "$test_model" framework_package)
board_header=$(python3 scripts/model.py get "$test_model" board_header)
board_id=$(python3 scripts/model.py get "$test_model" board_id)
model_flags="-DODN_BOARD_HEADER=\"$board_header\" -DODN_BOARD_ID=$board_id"
test_dir=$(mktemp -d "${TMPDIR:-/tmp}/opendmx-web-tests.XXXXXX")
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM
pio_dir=${PLATFORMIO_CORE_DIR:-$HOME/.platformio}
${CC:-cc} -std=c11 -Wall -Wextra -Werror -DSTM32F1 $model_flags \
    -DMBEDTLS_CONFIG_FILE='"odn_mbedtls_config.h"' -Ithird_party/mbedtls/include -Ithird_party/mbedtls/library \
    -ffunction-sections -fdata-sections -Iinclude -Isrc/network -Isrc/starter \
    -I"$pio_dir/packages/$framework/include" \
    -I.pio/libdeps/${test_pio_env}/${lwip_dependency}/src/include \
    tests/web_flash_guard_test.c src/starter/web.c src/starter/security.c third_party/mbedtls/library/sha256.c third_party/mbedtls/library/platform_util.c third_party/mbedtls/library/constant_time.c -Wl,--gc-sections -o "$test_dir/web"
${CC:-cc} -std=c11 -Wall -Wextra -Werror -DSTM32F1 -DODN_DEBUG $model_flags \
    -DMBEDTLS_CONFIG_FILE='"odn_mbedtls_config.h"' -Ithird_party/mbedtls/include -Ithird_party/mbedtls/library \
    -ffunction-sections -fdata-sections -Iinclude -Isrc/network -Isrc/starter -Isrc/dmx \
    -I"$pio_dir/packages/$framework/include" \
    -I.pio/libdeps/${test_pio_env}/${lwip_dependency}/src/include \
    tests/web_flash_guard_test.c src/starter/web.c src/starter/security.c third_party/mbedtls/library/sha256.c third_party/mbedtls/library/platform_util.c third_party/mbedtls/library/constant_time.c -Wl,--gc-sections -o "$test_dir/web-debug"
"$test_dir/web"
"$test_dir/web-debug"

${CC:-cc} -std=c11 -Wall -Wextra -Werror -Isrc/starter tests/http_encoding_test.c src/starter/http_encoding.c -o "$test_dir/http-encoding"
"$test_dir/http-encoding"
