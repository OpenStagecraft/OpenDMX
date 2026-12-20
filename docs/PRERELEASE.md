# OpenDMXNode 0.1.0-alpha.1 — experimental release

This is an experimental release for the mapped STM32F107VCT6 ArtNet-1024 dual-port board. Other boards and pinouts are unsupported. It has not been certified; do not use it for safety-critical control. Earlier locally built images with the same version label were development probes and are not this release.

## Files and installation

- `update.odn`: application update for a node already running a compatible OpenDMXNode bootloader.
- `install.hex`: bootloader, application and cleared staging marker for initial SWD programming. It does not intentionally erase saved OpenDMXNode settings; factory readout-protection removal can mass-erase the MCU, including factory firmware and settings.
- `bootloader.bin` and `application.bin`: individual images; prefer `install.hex` for initial installation.
- `SHA256SUMS`: checksums for the release files.

See [installation](installation.md) for required hardware, factory firmware replacement, updates and recovery. First-time defaults use DHCP. Ordinary updates preserve settings, but a factory reset removes settings, scenes and the password. The bootloader retries a valid interrupted staged copy; there is no known-good application rollback. A failed bootloader or invalid staging record can require SWD recovery.

## Known limitations

- The management interface uses unencrypted HTTP. The optional password is off by default and its reusable credential can be intercepted and replayed. Read-only status and settings remain available. Use a trusted network. Firmware updates are not signed.
- Both DMX directions were checked in short device-to-device tests, including a five-minute mixed-direction run. The physical Identify action was checked on both switches; other physical switch actions need more validation. DMX timing and waveform compliance have not been measured with instruments. Longer-duration, peak-load and worst-case memory checks remain open.
- The C runtime heap is capped and monitored separately from lwIP. The configured stack reserve is not a measured worst-case bound. Some update interruption paths, cold starts, DHCP, recovery, controller interoperability and the port 2 sACN input path need further testing.
- sACN synchronization and universe discovery are incomplete. The Art-Net OEM code is provisional, and automatic IP addresses may change if it is changed.
- Factory board variants may have different wiring. Verify the board and SWD connections before programming. Factory firmware may not be recoverable without a separately available compatible image.

OpenDMXNode project code is GPL-3.0-or-later. Bundled libraries and tools have separate notices and requirements; see [third-party materials](THIRD-PARTY.md).
