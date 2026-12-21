# ArtNet-DMX2 development

The ArtNet-DMX2 profile uses `include/boards/artnet_dmx2.h`, PlatformIO board `artnet_dmx2`, and the `artnet_dmx2_bootloader`, `artnet_dmx2_starter` and `artnet_dmx2_debug` environments. The legacy image identity is `0x46313037`; retain it for compatibility with existing installations. It is a firmware image identifier, not a hardware identity read from the MCU.

## Build

Install the dependencies described in the [developer guide](https://github.com/OpenStagecraft/OpenDMX/blob/main/DEVELOPER.md), then run from the repository root:

```sh
npm ci
pio run -e artnet_dmx2_bootloader -e artnet_dmx2_starter
python3 scripts/pack-firmware.py .pio/build/artnet_dmx2_starter/firmware.bin --model artnet-dmx2 \
  --application-elf .pio/build/artnet_dmx2_starter/firmware.elf \
  --bootloader .pio/build/artnet_dmx2_bootloader/firmware.bin \
  --bootloader-elf .pio/build/artnet_dmx2_bootloader/firmware.elf \
  --install .pio/build/artnet_dmx2_starter/install.hex
```

This generates an update at `.pio/build/artnet_dmx2_starter/firmware.odn` and an initial-install image at `.pio/build/artnet_dmx2_starter/install.hex`. The installation image contains bootloader, application and a cleared staging marker; it does not intentionally erase saved OpenDMXNode settings. Factory protection removal may erase all flash. See the [installation guide](installation.md) for programming and recovery.

`pio run -e artnet_dmx2_debug` builds an optional read-only `odn_debug_report` through `ODN_DEBUG`; the normal firmware does not contain that mailbox. Use the corresponding ELF and `src/network/diagnostics.h`.

After committing release source and building both release environments, `scripts/package-release.sh /tmp/opendmx-release artnet-dmx2` packages this board's firmware, checksums, notices, source and build materials from a clean tree. The published release matrix produces `artnet-dmx2.zip` and the matching `artnet-dmx2.odn`.
