# Developer guide

OpenDMXNode targets the [ArtNet-DMX2](docs/models/artnet-dmx2.md) STM32F107VCT6 dual-port controller. Board selection is in [include/boards/board.h](include/boards/board.h), with the current pin definitions in [include/boards/artnet_dmx2.h](include/boards/artnet_dmx2.h). The [hardware models guide](docs/hardware-models.md) explains the remaining port-count and image-compatibility work; the MCU name alone does not establish board compatibility. Setup information is in the [configuration guide](docs/index.md).

## Build

Install PlatformIO Core, Python 3, Node.js and npm. The build uses the pinned STM32 platform, ARM toolchain and libopencm3 configuration in [platformio.ini](platformio.ini), and downloads lwIP on the first build. The application build also uses the pinned Terser development dependency to minify the embedded JavaScript. Dependencies and distribution requirements are described in [docs/THIRD-PARTY.md](docs/THIRD-PARTY.md).

```sh
npm ci
pio run -e artnet_dmx2_bootloader -e artnet_dmx2_starter
python3 scripts/pack-firmware.py .pio/build/artnet_dmx2_starter/firmware.bin \
  --bootloader .pio/build/artnet_dmx2_bootloader/firmware.bin \
  --install .pio/build/artnet_dmx2_starter/install.hex
```

This generates an application update `.pio/build/artnet_dmx2_starter/firmware.odn` and a sparse initial-install image `.pio/build/artnet_dmx2_starter/install.hex`. The latter contains bootloader, application and a cleared staging marker; it does not intentionally erase saved settings. Build artifacts are ignored by Git. Do not infer release readiness from a successful build.

## Program and debug

[Installation](docs/installation.md) covers initial SWD programming, destructive replacement of factory firmware, and recovery. The normal build does not include an SWD control mailbox. `pio run -e artnet_dmx2_debug` enables a read-only `odn_debug_report` through `ODN_DEBUG`; use the matching ELF and [diagnostics.h](src/network/diagnostics.h). The optional report is not included in normal firmware.

## Tests

Run host tests from the repository root:

```sh
sh scripts/test-native.sh
sh scripts/test-network-native.sh
sh scripts/test-web-native.sh
```

[Device testing](docs/DEVICE-TESTING.md) describes the two-node checks and overnight soak. Those checks exercise real data paths but do not establish worst-case memory use or physical timing compliance. [PROGRESS.md](PROGRESS.md) records what was actually tested; [TODO.md](TODO.md) records remaining work.

## Board IDs and update compatibility

Each incompatible board and flash-layout profile needs a unique 32-bit `BOARD_ID` in its board header. ArtNet-DMX2 uses `0x46313037u` in [artnet_dmx2.h](include/boards/artnet_dmx2.h); retain that value for existing ArtNet-DMX2 installations. It is an assigned image identity, not a hardware identifier read from the MCU. A printed model name, MCU or enclosure alone does not prove compatibility.

An `.odn` update starts with a 16-byte little-endian header: four bytes `ODN1`, followed by the board ID, application length and CRC32 as three 32-bit integers. During web upload, the running application compares the header ID with its compiled `BOARD_ID` and validates the image. The installed bootloader independently repeats the ID and integrity checks before copying the staged application. The displayed `BOARD_NAME`, release filename and firmware version are not checked for compatibility. CRC detects accidental corruption; it does not authenticate the image or prevent a deliberately incorrect board ID.

To add an incompatible board profile:

1. Assign and document an unused `BOARD_ID` in the new board header. Keep an inventory of assigned IDs and never reuse the existing ArtNet-DMX2 ID for an incompatible board or layout. Give incompatible hardware revisions separate IDs unless their firmware, bootloader, memory layout and update behavior are demonstrably interchangeable.
2. Define model-specific PlatformIO board settings and bootloader, application and debug environments in [platformio.ini](platformio.ini). Ensure the bootloader and application both select the new header through `ODN_BOARD_HEADER`; both must compile with the same ID. Update the linker scripts, flash regions, vector validation, drivers and installation/recovery procedure as required by the actual hardware.
3. Make [pack-firmware.py](scripts/pack-firmware.py) model-aware before generating another model's packages. It currently hard-codes `0x46313037` and the ArtNet-DMX2 flash layout. Selecting a different header does **not** change the `.odn` header; changing the packer's single global ID would instead break packages for the existing board. Select and validate the ID and layout by model, and reject unknown models and mismatched build inputs.
4. Update [package-release.sh](scripts/package-release.sh) and the [release matrix](.github/workflows/release.yml) to select matching model-specific binaries and packaging parameters. Check that the standalone update and ZIP contain the same correctly identified `.odn`, and that the initial-install image contains the matching bootloader and application.
5. Add automated checks for the generated header and verify that the application and bootloader accept a matching ID and reject other IDs, including across both models. Test interrupted updates and recovery on the actual hardware before claiming support. A mismatched bootloader can reject updates even when the application accepts them; changing an existing installation's ID requires a separately planned compatible migration or SWD recovery.

The existing [hardware models guide](docs/hardware-models.md) lists the supported profile and the remaining work for additional boards. The compile-time port-count guard and the current packaging limitations must remain in place until the other model's complete implementation is ready.

## Design and release references

- [Management API](docs/API.md), [live-save/restart behavior](docs/RESTARTS.md), and [Flash and compression measurements](docs/FLASH-OPTIMIZATION.md).
- [Roadmap](ROADMAP.md), [pre-release notes](docs/PRERELEASE.md) and [third-party obligations](docs/THIRD-PARTY.md).
- Initial install and recovery require SWD. Updates use unsigned images protected by an integrity checksum; failed updates do not have a known-good application rollback.
- Static RAM is limited. The application limits the C runtime heap to 1,536 bytes, with a linker-checked 6,144-byte stack reserve; the latter is not a proven worst-case stack requirement. C heap diagnostics measure the program break, including memory the allocator retains after a free. No C heap allocations are permitted from interrupt context. The separate lwIP heap has its own accounting. The sampled stack gap does not subtract C heap use and cannot establish worst-case headroom.
- Git ignores `dist/`, `.pio/` and `investigation/`. Generate and review release artifacts and accompanying notices separately; do not commit generated binaries.

## Documentation site

The documentation in `docs/` is built with Zensical. To preview or check it locally with Python 3.14:

```sh
python3 -m venv /tmp/opendmx-docs-venv
/tmp/opendmx-docs-venv/bin/pip install --require-hashes --only-binary :all: -r docs-requirements.txt
/tmp/opendmx-docs-venv/bin/zensical build --strict
/tmp/opendmx-docs-venv/bin/zensical serve
```

The generated `site/` directory is ignored by Git. The Pages workflow runs only when a GitHub release is published and builds the release tag's documentation; pushes alone do not deploy it. Configure the repository's Pages source as GitHub Actions before the first deployment. Deployment has not yet been exercised for this empty repository.

A ready-to-copy [desktop browser review prompt](WEB-UI-REVIEW-PROMPT.md) covers functional and UI/UX checks without uploading firmware.

## Release artifacts

After committing the release source, build both firmware environments and run `scripts/package-release.sh /tmp/opendmx-release artnet-dmx2` from a clean working tree. It packages firmware, checksums, notices, exact dependency sources and build objects. Published releases trigger a model matrix; each supported model receives a `<model>.zip` with those materials and a separate `<model>.odn` update identical to the copy in the ZIP. Existing assets are not overwritten. Review the resulting files and distribution requirements before publishing, including how the materials accompany a standalone update download. The legacy alpha.1 assets remain unchanged.
