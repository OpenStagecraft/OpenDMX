# OpenDMXNode 0.1.0-alpha.3 — experimental release

This prerelease supports the ArtNet-DMX2 dual-port STM32F107VCT6 board. The four-port controller and other board variants are not yet supported.

## Highlights

- The Overview page can turn the identification light on or off. The light resets on restart.
- Compressed web assets free application flash. Saved scenes are read from flash, and incremental configuration writes reduce save-time stack use while retaining redundant records.
- A receiver-direction fix prevents management saves from reconfiguring an active DMX input as a transmitter.
- Optional developer telemetry, board-aware packaging, recovery checks and installation documentation have been improved.

## Files and installation

- `artnet-dmx2.odn` updates an existing node with a compatible OpenDMXNode bootloader.
- `artnet-dmx2.zip` includes the update, the SWD installation image for first installation, checksums, notices and source/build materials.

Follow [installation and recovery](installation.md). The project does not provide stock firmware; returning to stock requires a separately obtained compatible image. Firmware updates are not signed. Read the [third-party notices](../../THIRD-PARTY.md) when redistributing.

## Validation and limitations

A preceding development build completed a 9-hour mixed-direction Art-Net soak with no unexpected frame mismatches or resets. The UART direction fix passed short reversed-direction device-to-device checks and a port 2 sACN input test. The identification API and LED pin were checked on hardware. The exact alpha.3 release binary has not undergone that overnight soak. Two UART errors during the soak and one later error remain unexplained; further recovery, concurrency, network and interoperability checks remain in the [work list](https://github.com/OpenStagecraft/OpenDMX/blob/main/TODO.md).

The optional management password is disabled by default and uses unencrypted HTTP; use a trusted network. sACN synchronization and discovery are incomplete. The Art-Net OEM code remains provisional, so automatic addresses may change if it changes later. No instrumented DMX waveform compliance is claimed.
