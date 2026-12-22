# ArtNet-DMX2 installation and recovery

## Before installation

OpenDMXNode currently targets the ArtNet-DMX2 two-port board with an STM32F107VCT6 and the wiring in the project board definition. Do not assume that another unit with the same name or MCU has the same pinout. This is experimental firmware; a successful install has been demonstrated on the development unit, but factory-to-release installation and recovery still need broader validation.

**The first installation replaces the factory firmware.** Factory readout protection was enabled on the tested unit; removing it caused a mass erase of the MCU flash, including factory firmware and settings. The project has no stock firmware image or verified method to restore it. Once replaced, stock firmware cannot currently be restored using project materials. The factory web interface cannot install an OpenDMXNode update file.

Installation requires a supported board, its normal power supply, an ST-Link-compatible SWD programmer, OpenOCD, and a compatible OpenDMXNode initial-install image. Use a common ground and correct target-voltage sensing; do not connect two power supplies to the same target supply without knowing the hardware. Remove lighting connections during programming.

### SWD connections on the photographed board

On the photographed development board, the four-pad header marked **J101** is beside the crystal and the main MCU. With the two DMX connectors at the top and the power connector at the bottom, the following programmer connections were identified from top to bottom:

![Development board and the four-pad J101 header, shown without a programmer](images/board-swd-header.jpg)

| J101 position | Signal | Wire in the reference setup |
| --- | --- | --- |
| Top | 3.3 V | Green |
| Second | SWDIO | Blue |
| Third | SWCLK | Purple |
| Bottom | Ground | White |

Wire colours are specific to that setup, not a standard. Confirm the signal and voltage connections for the programmer and board in use; a similar-looking board may be wired differently. The separate six-hole J102 footprint is not the J101 header. These connections have not been independently verified for other units or board revisions.

![Development board with the ST-Link programmer connected to J101](images/board-swd-connected.jpg)

## Obtain the installation image

Use `install.hex` from the board-specific release ZIP for this exact board. The ZIP also contains license notices, source and build materials. Developers can build it with the instructions in the [board development guide](development.md). A `.odn` file is for web updates of a node that already has the compatible OpenDMXNode bootloader; it is not the initial factory installation image.

## Program over SWD

1. Connect the programmer to the identified SWD signals and target-voltage reference; power the board as required by its hardware and programmer. Check the detected device and board wiring before erasing anything.
2. If readout protection is active, removing it causes a mass erase on the tested STM32F107. This is destructive. After confirming the target and accepting the loss of factory firmware and settings, the following OpenOCD command was used on the development unit:

   ```sh
   openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
     -c 'adapter speed 100; init; halt; stm32f1x unlock 0; reset halt; shutdown'
   ```

   The project's normal programming script deliberately refuses to remove protection or change option bytes. If protection remains active after resetting, cycle target power and recheck before attempting to program. The procedure for other board variants is not validated.
3. For an already-unlocked supported target, from a source checkout with the generated image, run:

   ```sh
   python3 scripts/program-firmware.py --model artnet-dmx2 \
     --image .pio/build/artnet_dmx2_starter/install.hex
   ```

   For a downloaded image, change the `--image` path. `--dry-run` prints the selected OpenOCD command without accessing hardware. The model's OpenOCD script checks the detected MCU and readout-protection status, programs and verifies the image, and resets the device. It erases the flash pages occupied by the image; it does not intentionally erase saved OpenDMXNode settings. A matching MCU ID alone cannot prove board compatibility, and the wrapper does not prove that the image is for the selected board.
4. Connect Ethernet to a network with DHCP, find the lease for `OpenDMXNode`, and open its address in a browser. Defaults are DHCP and no management password. Configure the ports and network before connecting DMX equipment.

A repeated, independently validated factory installation and recovery is still needed before this can be considered a complete novice installation procedure.

## Update an existing OpenDMXNode

Download the board-specific `.odn` application update from the release. The ZIP from the same release contains the identical update, first-install image, checksums, notices and source/build materials. The ZIP is not required to install an update. On a trusted network, open **Maintenance**, select the `.odn` file under **Firmware update**, and follow the page's instructions. The node stages the update and restarts to install it. Ordinary updates preserve configuration. The image has a checksum, but is not signed; verify the source of the file. An update cannot replace the bootloader; that requires SWD.

## Reset and recovery

To restore defaults, power off, hold **RST** while powering on, and keep holding for about two seconds. This removes saved configuration, scenes and the optional password and returns the node to DHCP. The physical reset procedure needs further hardware validation. A normal software restart is available in Maintenance.

The bootloader retries a valid interrupted staged installation, but there is no known-good application rollback. If an update fails or the node will not boot, reload the matching release ZIP's `install.hex` over SWD using the programming procedure above. The installation image does not intentionally erase configuration or scenes, so reflashing alone does not reset damaged or unwanted settings. If the firmware runs but settings need to be cleared, use the physical reset procedure above. Update interruption and the physical reset procedure have not been fully validated on hardware.
