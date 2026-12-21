# Changelog

## Unreleased

- Organize general documentation separately from model-specific installation, development, photographs and release notes.
- Clarify that existing nodes need only the matching `.odn` update, and that stock firmware and stock recovery are unavailable from the project.
- Select model IDs, memory layouts, build environments, dependencies and packaging parameters from shared PlatformIO profiles; generate the release matrix from those profiles.
- Add model-aware firmware packaging and OpenOCD selection, with profile validation and a programming dry run. Additional hardware remains unsupported until its drivers, layout and recovery are validated.

## 0.1.0-alpha.2

- Identify the tested two-port hardware as ArtNet-DMX2 in the firmware, board definitions and documentation.
- Add compile-time board selection and model-specific PlatformIO environments as a foundation for additional hardware. Four-port firmware is not yet supported.
- Organize board photographs, SWD wiring and compatibility guidance by model; document board ID and update-package requirements for future models.
- Publish one board-specific ZIP containing firmware, installation image, checksums, notices and source/build materials, plus a separate matching `.odn` update.
- Generalize project documentation wording and clarify installation and release guidance.
- Add board-selection and four-port configuration-codec checks. A board-name development build was installed and verified; long-duration testing and validation of the exact release build remain open.

## 0.1.0-alpha.1 — 2026-12-20

Initial experimental release for the mapped STM32F107VCT6 two-port board, now documented as ArtNet-DMX2.

- Art-Net and sACN input/output, per-port configuration, saved scenes, signal-loss behavior and configurable physical switches.
- Browser configuration, DHCP and static addressing, optional management password, diagnostics, firmware updates and SWD installation/recovery guidance.
- Device-to-device DMX checks, native tests and documentation. Longer-duration operation, physical timing, recovery and interoperability remained under validation.
