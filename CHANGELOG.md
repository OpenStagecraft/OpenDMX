# Changelog

## 0.1.0-beta.1 — 2026-12-22

- Add opt-in legacy ArtDmx subnet broadcast and optional periodic ArtPoll broadcasts and broadcast reply copies, while retaining unicast replies.
- Generate the minified CryptoJS browser bundle from its readable source during the build.
- Consolidate release history in the changelog and retain board-specific installation guidance in the model documentation.
- Verify alpha.3 release installation and update files, configuration and scene persistence, DHCP startup, and an isolated rebuild with a modified libopencm3 library.
- Document the ArtNet-DMX2 board components and SWD recovery, and simplify the remaining work list.

Validation: the changes above include short target checks and the documented alpha.3 package verification. The exact beta.1 image has not undergone the preceding overnight soak. Two early UART errors in that soak remain unexplained. Instrumented DMX timing compliance was not established.

## 0.1.0-alpha.3 — 2026-12-21

- Add an Overview identification-light toggle and a temporary, password-protected control API when enabled.
- Keep an active DMX receiver configured as input when a management save resumes other ports.
- Add developer-gated UART, DMX queue, Ethernet descriptor and pbuf pool telemetry, with optional soak reporting.
- Write configuration records incrementally, reducing save-time stack allocation while preserving redundant records.
- Compress the built web interface and JavaScript with gzip, with explicit rejection handling for incompatible clients.
- Read saved scene levels from the committed flash record and reuse one temporary frame, reducing static RAM on the current board.
- Avoid erasing and rewriting unchanged configuration records; factory reset still forces a fresh commit.
- Measure flash, RAM and configuration storage options for multi-model support.
- Widen port-configuration controls so the switch identification action remains readable.
- Check firmware ELF model identities and binary contents before packaging, preventing accidental cross-model artifacts.
- Extend interrupted update and configuration recovery checks.
- Record the current and projected four-port configuration storage requirements in a native layout check.
- Include application and bootloader build objects and relinking guidance in release packages.
- Organize general documentation separately from model-specific installation, development, photographs and release notes.
- Clarify that existing nodes need only the matching `.odn` update, and that stock firmware and stock recovery are unavailable from the project.
- Select model IDs, memory layouts, build environments, dependencies and packaging parameters from shared PlatformIO profiles; generate the release matrix from those profiles.
- Add model-aware firmware packaging and OpenOCD selection, with profile validation and a programming dry run. Additional hardware remains unsupported until its drivers, layout and recovery are validated.

Validation: a preceding development build completed a 9-hour mixed-direction Art-Net soak with no unexpected mismatches or resets. Two early UART errors remain unexplained. The receiver fix passed short reversed-direction and port 2 sACN checks; the exact alpha.3 release image did not undergo that soak. Instrumented DMX timing compliance was not established.

## 0.1.0-alpha.2

- Identify the tested two-port hardware as ArtNet-DMX2 in the firmware, board definitions and documentation.
- Add compile-time board selection and model-specific PlatformIO environments as a foundation for additional hardware. Four-port firmware is not yet supported.
- Organize board photographs, SWD wiring and compatibility guidance by model; document board ID and update-package requirements for future models.
- Publish one board-specific ZIP containing firmware, installation image, checksums, notices and source/build materials, plus a separate matching `.odn` update.
- Generalize project documentation wording and clarify installation and release guidance.
- Add board-selection and four-port configuration-codec checks. A board-name development build was installed and verified; long-duration testing and validation of the exact release build remain open.

Validation at release: short device-to-device checks included a five-minute mixed-direction run. The exact alpha.2 release image had not been tested on hardware. Instrumented timing and longer-duration tests remained open.

## 0.1.0-alpha.1 — 2026-12-20

Initial experimental release for the mapped STM32F107VCT6 two-port board, now documented as ArtNet-DMX2.

- Art-Net and sACN input/output, per-port configuration, saved scenes, signal-loss behavior and configurable physical switches.
- Browser configuration, DHCP and static addressing, optional management password, diagnostics, firmware updates and SWD installation/recovery guidance.
- Device-to-device DMX checks, native tests and documentation. Longer-duration operation, physical timing, recovery and interoperability remained under validation.
