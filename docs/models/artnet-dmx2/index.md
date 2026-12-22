# ArtNet-DMX2

ArtNet-DMX2 is the working model name for the mapped two-port STM32F107VCT6 board supported by OpenDMXNode. This identification applies to the pictured board and its documented wiring. Similar names, enclosures or processors do not establish compatibility with another board revision.

![ArtNet-DMX2 enclosure](images/node-enclosure.jpg)

The [control panel](images/node-control-panel.jpg) provides Ethernet, power, reset and two physical switches. OpenDMXNode makes switch actions configurable; the original enclosure labels may not describe the configured action.

The compile-time profile is `model:artnet_dmx2`, using `boards/artnet_dmx2.h`. Release packages use the `artnet-dmx2` model identifier. The `artnet_dmx2_bootloader`, `artnet_dmx2_starter` and `artnet_dmx2_debug` build environments target this profile. The image identity and firmware compatibility rules are unchanged.

## Board components

The following components were identified on the photographed board. Reference designators are included where established during inspection; an unknown reference is not an assertion about another revision.

| PCB reference | Component | Function |
| --- | --- | --- |
| Not established | STM32F107VCT6 | Main microcontroller, with 256 KiB flash and 64 KiB SRAM. |
| Not established | LAN8720A | Ethernet PHY, identified through its management registers at address 0. |
| U103 | 75176B (SN75176B-compatible) | RS-485 transceiver for DMX port 1. |
| U104 | 75176B (SN75176B-compatible) | RS-485 transceiver for DMX port 2. |
| X1 | 25 MHz oscillator, marked `250` | Microcontroller clock reference. |
| DD1, DD2 | SOT-23 devices marked `712` | Parts near the DMX connector routing; their exact identity has not been confirmed. |

The transceiver markings do not establish a manufacturer. Check markings and wiring independently on other boards.

## Installation and wiring

The [installation and recovery guide](installation.md) describes the J101 programming connections, initial installation and recovery limitations for this board. The [original board photograph](images/board-swd-header.jpg) and [connected programmer photograph](images/board-swd-connected.jpg) show the reference setup.

An [annotated illustration](images/board-swd-header-2.png) labels the reported J101 signal order. Its underlying board details were altered during image generation, so it is not a photographic record or a basis for identifying other board revisions. Confirm connections against the original photograph, the wiring table and the actual board.

See [board build instructions](development.md) for model-specific development and [hardware models](../../hardware-models.md) for supported and planned models, compatibility boundaries and additional board requirements.

## Reference listing

A [two-port product listing](https://www.aliexpress.com/item/1005007756112943.html) is a reference example, not a compatibility guarantee. Listings and board revisions can change. Compare the actual hardware with the documented board and pinout.

The Overview identification light controls the green STA indicator on this board.
