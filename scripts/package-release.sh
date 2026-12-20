#!/bin/sh
set -eu
# Run after building and committing the exact source to be released.
out=${1:?Provide an output directory}
core=${PLATFORMIO_CORE_DIR:-$HOME/.platformio}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp .pio/build/f107_starter/firmware.bin "$out/application.bin"
cp .pio/build/f107_bootloader/firmware.bin "$out/bootloader.bin"
python3 scripts/pack-firmware.py "$out/application.bin" --output "$out/update.odn" --bootloader "$out/bootloader.bin" --install "$out/install.hex"
tmp=$(mktemp -d "${TMPDIR:-/tmp}/opendmx-release.XXXXXX")
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir -p "$tmp/source" "$tmp/dependencies" "$tmp/build-objects"
git archive HEAD | tar -x -C "$tmp/source"
cp -R "$core/packages/framework-libopencm3" "$tmp/dependencies/libopencm3"
cp -R .pio/libdeps/f107_starter/STABLE-2_2_1_RELEASE "$tmp/dependencies/lwip-2.2.1"
cp -R "$core/packages/toolchain-gccarmnoneeabi/distro-info/licenses" "$tmp/dependencies/toolchain-licenses"
cp -R .pio/build/f107_starter/src .pio/build/f107_starter/lwip .pio/build/f107_starter/mbedtls "$tmp/build-objects/"
cp .pio/build/f107_starter/libFrameworkLibOpenCM3.a "$tmp/build-objects/"
cp .pio/build/f107_starter/firmware.elf "$tmp/build-objects/"
tar -czf "$out/source-and-build-materials.tar.gz" -C "$tmp" .
cp docs/THIRD-PARTY.md docs/GPL-3.0.txt docs/LIBOPENCM3-LGPL-3.0.txt docs/LWIP-LICENSE.txt "$out/"
cp third_party/crypto-js/LICENSE "$out/CRYPTOJS-LICENSE.txt"
cp third_party/mbedtls/LICENSE "$out/MBEDTLS-LICENSE.txt"
(cd "$out" && sha256sum application.bin bootloader.bin update.odn install.hex source-and-build-materials.tar.gz THIRD-PARTY.md GPL-3.0.txt LIBOPENCM3-LGPL-3.0.txt LWIP-LICENSE.txt CRYPTOJS-LICENSE.txt MBEDTLS-LICENSE.txt > SHA256SUMS)
