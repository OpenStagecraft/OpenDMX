# Hardware models

OpenDMXNode is being structured to support multiple hardware models. Hardware that looks similar or uses the same MCU can have different transceiver, Ethernet, switch, power and flash layouts. Do not install firmware on a board unless its exact profile is listed as supported and the release identifies that model.

| Model | Status | Profile | Ports |
| --- | --- | --- | ---: |
| [ArtNet-DMX2](models/artnet-dmx2.md), STM32F107VCT6 dual-port board | Experimental alpha | `boards/artnet_dmx2.h` | 2 |
| Four-port unit ordered for investigation | Not supported; hardware details unknown | Not yet defined | 4 physical ports expected |

[ArtNet-DMX2 board details](models/artnet-dmx2.md) and the J101 installation photographs apply only to the pictured two-port board. The firmware and bootloader images are not interchangeable with an unknown four-port unit.

## Reference listings

These listings are reference examples:

- [Two-port unit, AliExpress item 1005007756112943](https://www.aliexpress.com/item/1005007756112943.html).
- [Ordered four-port unit, AliExpress item 1005012632379109](https://www.aliexpress.com/item/1005012632379109.html).

These are product references, not a compatibility list. Listings, suppliers and board revisions can change, and similar-looking devices may contain different hardware. The four-port listing's internal board has not been inspected. Match a device against the documented board and pinout before installing firmware.

## Adding a board

The build selects a board header through `include/boards/board.h`. The named `model:artnet_dmx2` profile in `platformio.ini` is selected at compile time by the existing `artnet_dmx2_bootloader`, `artnet_dmx2_starter` and `artnet_dmx2_debug` environments. The release workflow builds a model matrix and publishes a ZIP and direct `.odn` update for each supported model. The default is the existing two-port profile. Another header can be selected with the `ODN_BOARD_HEADER` preprocessor definition, but it must provide the same hardware interface as the drivers and have its own image identity. A compile-time guard currently rejects port counts other than two: selection alone does not make another model supported.

Before making a new profile, establish the MCU and memory, board revision, Ethernet PHY and clock, transceiver direction and DMX wiring, timer/UART/DMA mapping, switch and LED wiring, power, SWD access, and factory firmware and recovery constraints. Confirm physical port capabilities separately; do not infer them from the enclosure or from a board using the same chip.

The current image header uses `0x46313037` for the existing board. Despite its MCU-like value, it is a legacy image identity, not evidence that another STM32F107 board is compatible. Assign a distinct identity to each incompatible hardware/flash profile and update the packer, model-aware release packaging, linker layout and bootloader validation together. The current packer and release packager intentionally support only the existing identity and must not be reused for a new model without this work. See [board ID and update compatibility instructions](https://github.com/OpenStagecraft/OpenDMX/blob/main/DEVELOPER.md#board-ids-and-update-compatibility) for the detailed development checklist. Do not reuse the existing package format or installation image without confirming its memory layout and compatibility. CRC checks detect corruption, not malicious or incorrectly identified firmware.

## Four-port work still required

- Generalize configuration defaults, persistence, scenes, API responses/forms, diagnostics, physical drivers, switch handling and test tools; several paths explicitly assume two ports. The Art-Net route model and port configuration codec already support up to four, but that is not complete device support.
- Redesign configuration storage and migration before enabling four scenes: four 512-byte scenes alone consume one 2 KiB flash page, leaving no room for settings or integrity metadata. The current two-page redundant layout cannot simply be expanded without reviewing staging, application and recovery regions. Preserve existing two-port settings and power-loss recovery.
- Measure RAM and Flash under full four-port traffic. The current two-port target has limited headroom; four ports may need different buffering or different hardware resources.
- Test bootloader board-ID checks and reject images for other models; validate power-on safe transceiver states, direction changes, data paths and management on the actual unit.
