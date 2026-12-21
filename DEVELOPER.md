# Developer guide

OpenDMXNode is experimental open-source firmware for compatible networked DMX controllers. Board selection uses [include/boards/board.h](include/boards/board.h); supported profiles, model-specific build instructions, installation and hardware limitations are listed in the [hardware models guide](docs/hardware-models.md). Matching a processor or enclosure does not establish board compatibility.

## Build and program

Install PlatformIO Core, Python 3, Node.js and npm. The current implementation uses the pinned embedded platform, ARM toolchain and libopencm3 configuration in [platformio.ini](platformio.ini), downloads lwIP on the first build and uses Terser to minify the embedded JavaScript and the readable CryptoJS modules in `third_party/crypto-js` at build time. The generated bundle is not stored in Git. See [third-party materials](docs/THIRD-PARTY.md) for dependencies and distribution requirements.

Select the exact target profile from the [hardware models guide](docs/hardware-models.md), then follow its build, programming and recovery instructions. Build artifacts are ignored by Git. A successful build does not establish compatibility or release readiness.

## Tests

Run host tests from the repository root. Set `ODN_MODEL` to a supported profile name to select a model; without it the configured default is used:

```sh
sh scripts/test-native.sh
sh scripts/test-network-native.sh
sh scripts/test-web-native.sh
```

[Device testing](docs/DEVICE-TESTING.md) describes the two-node checks and overnight soak. Those checks exercise real data paths but do not establish worst-case memory use or physical timing compliance. [PROGRESS.md](PROGRESS.md) records what was actually tested; [TODO.md](TODO.md) records remaining work.

## Board IDs and update compatibility

Each incompatible board and flash-layout profile needs a unique 32-bit `board_id` in its `[model:...]` section in [platformio.ini](platformio.ini). The build passes this value to the board header as `ODN_BOARD_ID`; assigned IDs and compatibility details also belong in the relevant model guide. An ID is an assigned image identity, not a hardware identifier read from the MCU. A printed model name, MCU or enclosure alone does not prove compatibility.

An `.odn` update starts with a 16-byte little-endian header: four bytes `ODN1`, followed by the board ID, application length and CRC32 as three 32-bit integers. During web upload, the running application compares the header ID with its compiled `BOARD_ID` and validates the image. The installed bootloader independently repeats the ID and integrity checks before copying the staged application. The displayed `BOARD_NAME`, release filename and firmware version are not checked for compatibility. CRC detects accidental corruption; it does not authenticate the image or prevent a deliberately incorrect board ID.

To add an incompatible board profile:

1. Assign and document an unused `board_id` in the new model section. Keep an inventory of assigned IDs and never reuse an existing ID for an incompatible board or layout. Give incompatible hardware revisions separate IDs unless their firmware, bootloader, memory layout and update behavior are demonstrably interchangeable.
2. Define model-specific PlatformIO board settings and bootloader, application and debug environments in [platformio.ini](platformio.ini). Ensure the bootloader and application both select the new header through `ODN_BOARD_HEADER` and the same ID through `ODN_BOARD_ID`. Set the profile's OpenOCD target and a board-specific programming script that validates the actual MCU. Update the linker scripts, flash regions, vector validation, drivers and installation/recovery procedure as required by the actual hardware.
3. Set the model profile fields and use `--model` with [pack-firmware.py](scripts/pack-firmware.py). Supply each matching build ELF: the packer checks its embedded board ID and verifies that extracting its binary reproduces the supplied image. It rejects unknown models, mismatched binaries and invalid vectors or sizes. These checks prevent accidental cross-model packaging; they do not authenticate a maliciously modified ELF. The current shared flash and vector code and linkers impose layout constraints; generalize and validate them before using a different layout.
4. Add the profile and matching model-specific environments; [package-release.sh](scripts/package-release.sh) and the [release matrix](.github/workflows/release.yml) select environment names and package parameters from the profiles. Check that the standalone update and ZIP contain the same correctly identified `.odn`, and that the initial-install image contains the matching bootloader and application.
5. Add automated checks for the generated header and verify that the application and bootloader accept a matching ID and reject other IDs, including across both models. Test interrupted updates and recovery on the actual hardware before claiming support. A mismatched bootloader can reject updates even when the application accepts them; changing an existing installation's ID requires a separately planned compatible migration or SWD recovery.

The existing [hardware models guide](docs/hardware-models.md) lists the supported profile and the remaining work for additional boards. The compile-time port-count guard and the current packaging limitations must remain in place until the other model's complete implementation is ready.

## Design and release references

- [Management API](docs/API.md), [live-save/restart behavior](docs/RESTARTS.md), and [Flash and compression measurements](docs/FLASH-OPTIMIZATION.md).
- [Roadmap](ROADMAP.md), [pre-release notes](docs/PRERELEASE.md) and [third-party obligations](docs/THIRD-PARTY.md).
- Initial installation and recovery methods depend on the hardware profile. Updates use unsigned images protected by an integrity checksum; failed updates do not have a known-good application rollback.
- For the currently supported target, static RAM is limited. The application limits the C runtime heap to 1,536 bytes, with a linker-checked 6,144-byte stack reserve; the latter is not a proven worst-case stack requirement. C heap diagnostics measure the program break, including memory the allocator retains after a free. No C heap allocations are permitted from interrupt context. The separate lwIP heap has its own accounting. The sampled stack gap does not subtract C heap use and cannot establish worst-case headroom.
- Git ignores `dist/`, `.pio/` and `investigation/`. Generate and review release artifacts and accompanying notices separately; do not commit generated binaries.

## Documentation site

The documentation in `docs/` is built with Zensical. To preview or check it locally with Python 3.14:

```sh
python3 -m venv /tmp/opendmx-docs-venv
/tmp/opendmx-docs-venv/bin/pip install --require-hashes --only-binary :all: -r docs-requirements.txt
/tmp/opendmx-docs-venv/bin/zensical build --strict
/tmp/opendmx-docs-venv/bin/zensical serve
```

The generated `site/` directory is ignored by Git. The Pages workflow runs only when a GitHub release is published and builds the release tag's documentation; pushes alone do not deploy it. Configure the repository's Pages source as GitHub Actions before the first deployment. Published releases deploy the documentation for their release tag.

## Release artifacts

After committing the release source, follow the model-specific build and packaging instructions from a clean working tree. Packages contain firmware, checksums, notices, exact dependency sources and build objects. Published releases trigger a model matrix; each supported model receives a `<model>.zip` with those materials and a separate `<model>.odn` update identical to the copy in the ZIP. Existing assets are not overwritten. Review the resulting files and distribution requirements before publishing, including how the materials accompany a standalone update download. The legacy alpha.1 assets remain unchanged.

### Developer telemetry

The `artnet_dmx2_debug` environment enables `ODN_DEBUG` for additional SWD state and a read-only `/api/debug.json` endpoint. The regular firmware does not compile this endpoint or the additional per-event counters. [Device testing](docs/DEVICE-TESTING.md#developer-telemetry) describes the counters, reset semantics, overhead and `--debug-telemetry` soak option. Treat debug timing and high-water figures as observations of the instrumented build.
