# Developer guide

OpenDMXNode targets the mapped STM32F107VCT6 dual-port controller. Pin definitions are in [include/boards/generic_stm32f107_dual.h](include/boards/generic_stm32f107_dual.h); the MCU name alone does not establish board compatibility. User-facing setup is in the [user guide](docs/index.md).

## Build

Install PlatformIO Core, Python 3, Node.js and npm. The build uses the pinned STM32 platform, ARM toolchain and libopencm3 configuration in [platformio.ini](platformio.ini), and downloads lwIP on the first build. The application build also uses the pinned Terser development dependency to minify the embedded JavaScript. Dependencies and distribution requirements are described in [docs/THIRD-PARTY.md](docs/THIRD-PARTY.md).

```sh
npm ci
pio run -e f107_bootloader -e f107_starter
python3 scripts/pack-firmware.py .pio/build/f107_starter/firmware.bin \
  --bootloader .pio/build/f107_bootloader/firmware.bin \
  --install .pio/build/f107_starter/install.hex
```

This generates an application update `.pio/build/f107_starter/firmware.odn` and a sparse initial-install image `.pio/build/f107_starter/install.hex`. The latter contains bootloader, application and a cleared staging marker; it does not intentionally erase saved settings. Build artifacts are ignored by Git. Do not infer release readiness from a successful build.

## Program and debug

[Installation](docs/installation.md) covers initial SWD programming, destructive replacement of factory firmware, and recovery. The normal build does not include an SWD control mailbox. `pio run -e f107_debug` enables a read-only `odn_debug_report` through `ODN_DEBUG`; use the matching ELF and [diagnostics.h](src/network/diagnostics.h). The optional report is not included in normal firmware.

## Tests

Run host tests from the repository root:

```sh
sh scripts/test-native.sh
sh scripts/test-network-native.sh
sh scripts/test-web-native.sh
```

[Device testing](docs/DEVICE-TESTING.md) describes the two-node checks and overnight soak. Those checks exercise real data paths but do not establish worst-case memory use or physical timing compliance. [PROGRESS.md](PROGRESS.md) records what was actually tested; [TODO.md](TODO.md) records remaining work.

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

After committing the release source, build both firmware environments and run `scripts/package-release.sh /tmp/opendmx-release`. It packages firmware, checksums, notices, exact dependency sources and build objects. Published releases also trigger the firmware artifact workflow; existing assets are not overwritten. Review the resulting files and distribution requirements before publishing.
