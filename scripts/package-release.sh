#!/bin/sh
set -eu
# Run after building and committing the exact source to be released.
out=${1:?Provide an output directory}
model=${2:?Provide a supported model name}
app_env=$(python3 scripts/model.py get "$model" app_env)
boot_env=$(python3 scripts/model.py get "$model" boot_env)
framework=$(python3 scripts/model.py get "$model" framework_package)
framework_archive=$(python3 scripts/model.py get "$model" framework_archive)
lwip_dependency=$(python3 scripts/model.py get "$model" lwip_dependency)
installation_description=$(python3 scripts/model.py get "$model" installation_description)
if ! git diff --quiet || ! git diff --cached --quiet || [ -n "$(git ls-files --others --exclude-standard)" ]; then
    echo "Release source must be committed and the working tree clean" >&2
    exit 2
fi
core=${PLATFORMIO_CORE_DIR:-$HOME/.platformio}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp ".pio/build/$app_env/firmware.bin" "$out/application.bin"
cp ".pio/build/$boot_env/firmware.bin" "$out/bootloader.bin"
python3 scripts/pack-firmware.py "$out/application.bin" --model "$model" --application-elf ".pio/build/$app_env/firmware.elf" --output "$out/$model.odn" --bootloader "$out/bootloader.bin" --bootloader-elf ".pio/build/$boot_env/firmware.elf" --install "$out/install.hex"
tmp=$(mktemp -d "${TMPDIR:-/tmp}/opendmx-release.XXXXXX")
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir -p "$tmp/source" "$tmp/dependencies" "$tmp/build-objects/application" "$tmp/build-objects/bootloader"
git archive HEAD | tar -x -C "$tmp/source"
cp -R "$core/packages/$framework" "$tmp/dependencies/$framework"
cp -R ".pio/libdeps/$app_env/$lwip_dependency" "$tmp/dependencies/$lwip_dependency"
cp -R "$core/packages/toolchain-gccarmnoneeabi/distro-info/licenses" "$tmp/dependencies/toolchain-licenses"
cp -R ".pio/build/$app_env/src" ".pio/build/$app_env/lwip" ".pio/build/$app_env/lwip_httpd" ".pio/build/$app_env/mbedtls" "$tmp/build-objects/application/"
cp ".pio/build/$app_env/$framework_archive" ".pio/build/$app_env/firmware.elf" "$tmp/build-objects/application/"
cp -R ".pio/build/$boot_env/src" "$tmp/build-objects/bootloader/"
cp ".pio/build/$boot_env/$framework_archive" ".pio/build/$boot_env/firmware.elf" "$tmp/build-objects/bootloader/"
printf '%s\n' "$model" > "$out/MODEL.txt"
cat > "$out/README.txt" <<EOF
OpenDMXNode firmware package: $model

$model.odn is an application update for a compatible OpenDMXNode bootloader.
$installation_description Confirm the
exact board profile before installing either image.

SHA256SUMS lists checksums for the firmware and accompanying materials.
THIRD-PARTY.md and the license files contain distribution notices.
RELINKING.md explains the included source and build materials.
source-and-build-materials.tar.gz contains source and build materials.
The standalone update and its matching source and notices are available
from the same version and model at https://github.com/OpenStagecraft/OpenDMX/releases.
See https://openstagecraft.github.io/OpenDMX/ for installation and recovery.

Art-Net™ Designed by and Copyright Artistic Licence Engineering Ltd.
EOF
tar -czf "$out/source-and-build-materials.tar.gz" -C "$tmp" .
cp docs/THIRD-PARTY.md docs/RELINKING.md docs/GPL-3.0.txt docs/LIBOPENCM3-LGPL-3.0.txt docs/LWIP-LICENSE.txt "$out/"
cp third_party/crypto-js/LICENSE "$out/CRYPTOJS-LICENSE.txt"
cp third_party/mbedtls/LICENSE "$out/MBEDTLS-LICENSE.txt"
(cd "$out" && sha256sum MODEL.txt README.txt application.bin bootloader.bin "$model.odn" install.hex source-and-build-materials.tar.gz THIRD-PARTY.md RELINKING.md GPL-3.0.txt LIBOPENCM3-LGPL-3.0.txt LWIP-LICENSE.txt CRYPTOJS-LICENSE.txt MBEDTLS-LICENSE.txt > SHA256SUMS)
