# OpenDMXNode

OpenDMXNode is experimental replacement firmware for an Ethernet-to-DMX controller. It currently supports the ArtNet-DMX2 dual-port board with an STM32F107VCT6. Additional models, including a four-port unit, are planned and not yet supported.

## Features

- Two independently configured DMX input or output ports using Art-Net or sACN.
- Browser-based port, network, scene, switch and device configuration.
- Saved scenes and configurable behavior when the lighting signal is lost.
- DHCP by default, automatic 2.x.x.x or 10.x.x.x addressing, and custom IPv4.
- Optional management password, diagnostics and browser-based firmware updates.

The firmware is an experimental alpha. Physical switch behavior, long-duration reliability, recovery and interoperability still need validation. Use a trusted management network: the web interface uses unencrypted HTTP, including when a password is enabled.

## Documentation

The [hardware models guide](docs/hardware-models.md) lists supported and planned boards. The [configuration guide](docs/index.md) covers [installation](docs/installation.md), [features](docs/features.md) and [configuration](docs/configuration.md). The [documentation site](https://openstagecraft.github.io/OpenDMX/) is published with releases. First installation replaces the factory firmware and requires SWD programming; there is no factory web-update installation path.

For building, testing and debugging, see [DEVELOPER.md](DEVELOPER.md). The [management API](docs/API.md) is documented for integrations.

## To do

- Complete long-duration reliability, memory and recovery testing.
- Validate physical switches, network startup and more controller combinations.
- Prepare releases, distribution materials and installation guidance.
- Finish broader interoperability and standards work.

See [TODO.md](TODO.md) for the detailed work list.

Art-Net™ Designed by and Copyright Artistic Licence Engineering Ltd.

## License

OpenDMXNode project code is licensed under [GPL-3.0-or-later](LICENSE). Bundled components have their own licenses; see [third-party notices](docs/THIRD-PARTY.md).
