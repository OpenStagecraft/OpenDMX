# Four-port controller investigation

A four-port controller is planned for investigation. Its internal board, processor, pinout, memory layout and compatibility are unverified. **No firmware or installation procedure is available for it.** The [reference listing](https://www.aliexpress.com/item/1005012632379109.html) is an example, not a compatibility guarantee; listings and board revisions can change.

Before support can be enabled:

- Identify the actual MCU, memory, revision, Ethernet PHY, DMX transceivers, timer/UART/DMA mappings, switches, power, SWD access and recovery constraints.
- Generalize configuration defaults, persistence, scenes, management interfaces, physical drivers, switch handling and testing; several current paths assume two ports.
- Redesign and verify configuration storage and migration: four 512-byte scenes alone occupy an entire 2 KiB page in the existing profile, leaving no room for settings or integrity metadata. Review application, staging and recovery regions and preserve existing devices' power-loss recovery.
- Assign a distinct board identity and generalize the shared flash layout, implement bootloader checks and validate its model-aware build/release selection. See the [developer guide](https://github.com/OpenStagecraft/OpenDMX/blob/main/DEVELOPER.md#board-ids-and-update-compatibility).
- Measure RAM and flash under full traffic; test safe transceiver startup, directions, data paths, management, compatibility checks and recovery on the actual board.
