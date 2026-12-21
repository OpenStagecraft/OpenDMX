# Hardware models

OpenDMXNode uses compile-time board profiles. Similar-looking controllers, or controllers using the same MCU, can have different Ethernet, DMX, switch, power and flash layouts. Install firmware only when the exact board matches a supported profile and the release identifies that model.

| Model | Status | Ports |
| --- | --- | ---: |
| [ArtNet-DMX2](models/artnet-dmx2/index.md) | Experimental alpha | 2 |
| [Four-port controller](models/four-port/index.md) | Planned investigation; unsupported | 4 expected |

Each model guide contains its hardware details, installation and recovery instructions, build profile and validation boundaries. Release packages are board-specific; updates and initial installation images must not be assumed interchangeable.

## Adding a board

Establish the actual MCU, memory, revision, Ethernet PHY, DMX transceiver and peripheral wiring, switches, power, programmer connections, factory firmware and recovery constraints. Confirm port capabilities separately.

The build selects a board header through `include/boards/board.h`. Additional profiles require model-specific builds, a distinct image identity where compatibility differs, appropriate flash layout, drivers, update packaging, recovery procedures and testing. The current firmware rejects non-two-port profiles; the packer and release matrix read model definitions from `platformio.ini`, but the shared firmware memory layout must be generalized before adding incompatible hardware. See the [developer guide](https://github.com/OpenStagecraft/OpenDMX/blob/main/DEVELOPER.md#board-ids-and-update-compatibility) and each model's development notes before adding support.
