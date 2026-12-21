# Four-port controller investigation

A four-port controller is planned for investigation. Its internal board, processor, pinout, memory layout and compatibility are unverified. **No firmware or installation procedure is available for it.** The [reference listing](https://www.aliexpress.com/item/1005012632379109.html) is an example, not a compatibility guarantee; listings and board revisions can change.

Before support can be enabled:

- Identify the actual MCU, memory, revision, Ethernet PHY, DMX transceivers, timer/UART/DMA mappings, switches, power, SWD access and recovery constraints.
- Generalize configuration defaults, persistence, scenes, management interfaces, physical drivers, switch handling and testing; several current paths assume two ports.
- Redesign and verify configuration storage and migration. A native layout check measures the current two-port record at 1,180 bytes; extending the same layout to four ports would require 2,248 bytes, or two 2 KiB pages per redundant bank: four 512-byte scenes alone occupy an entire 2 KiB page in the existing profile, leaving no room for settings or integrity metadata. Review application, staging and recovery regions and preserve existing devices' power-loss recovery.
- Assign a distinct board identity and generalize the shared flash layout, implement bootloader checks and validate its model-aware build/release selection. See the [developer guide](https://github.com/OpenStagecraft/OpenDMX/blob/main/DEVELOPER.md#board-ids-and-update-compatibility).
- Measure RAM and flash under full traffic; test safe transceiver startup, directions, data paths, management, compatibility checks and recovery on the actual board.

## Optional resource optimization notes

The [network-to-DMX SRAM review](../../OPTIMIZATION.md#per-port-network-to-dmx-review) records possible buffer, DMA, packet parsing and merge-state optimizations, including estimated savings and compatibility risks. These are investigation options, not requirements for this model: first identify the hardware and measure a representative four-port build and workload, then pursue only the changes needed.
