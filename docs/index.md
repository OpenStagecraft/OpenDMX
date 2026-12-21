# OpenDMXNode documentation

OpenDMXNode is experimental replacement firmware for the ArtNet-DMX2 dual-port controller with an STM32F107VCT6. Check the board mapping before installing: products with similar names or the same processor may have different wiring.

![Blue Ethernet-to-DMX node used for development](images/artnet-dmx2/node-enclosure.jpg)

The [control panel](images/artnet-dmx2/node-control-panel.jpg) includes Ethernet, power, reset and two switches. Switch behavior is configurable in OpenDMXNode and may differ from the labels printed on the original enclosure.

- [Hardware models](hardware-models.md): supported hardware and planned board work.
- [Installation](installation.md): replacing factory firmware, first startup, updates and recovery.
- [Features](features.md): protocols, ports, scenes, switches and known limitations.
- [Configuration](configuration.md): network, lighting, scenes, management and reset.

This guide describes the current experimental alpha. Confirm board compatibility and read the installation and recovery guidance before installing. DMX timing, switches, recovery and long-duration operation still need further validation. Do not use this alpha where a failure could cause harm.

Art-Net™ Designed by and Copyright Artistic Licence Engineering Ltd.
