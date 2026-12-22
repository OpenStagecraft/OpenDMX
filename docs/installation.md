# Installation and recovery

Installation procedures and recovery options depend on the controller hardware. Start with the [hardware models](hardware-models.md) list, identify the exact board and revision, and follow its dedicated installation guide. Similar model names, enclosures and processors do not establish compatibility.

First installation may replace the factory firmware and erase its settings. The project has no stock firmware images or verified stock recovery method. After replacing stock firmware, restoration to stock is not currently possible using project materials. Read the board-specific warnings and recovery instructions before proceeding.

## Firmware files

Release downloads are labeled for a specific board. The board ZIP contains installation and update images, checksums, notices and source/build materials. An `.odn` file updates an existing node with a compatible OpenDMXNode bootloader; it is not a universal factory installation image. The initial installation image and programming method are described in the model's guide.

## Updating an existing node

Download the board-specific `.odn` from the release. The ZIP from the same release and for the same board contains the identical update, initial-install image, checksums, notices and corresponding source/build materials. The ZIP is not required to install an update. On a trusted network, open **Maintenance**, select the `.odn` file under **Firmware update**, and follow the page's instructions. The node stages the update and restarts. Ordinary updates preserve configuration; interruptions and recovery require further validation.

The update checks its assigned board ID and a checksum, but the ID does not identify the physical board or revision and the image is not signed. Confirm the board, bootloader and release source before updating. Bootloader replacement and recovery may require a hardware programmer; consult the board guide.

## Reset and recovery

A factory reset removes saved configuration, scenes and the optional management password. The physical reset procedure and recovery connections are hardware-specific; consult the model guide. A normal software restart is available in **Maintenance**. The current bootloader has no known-good application rollback, and a failed update can require hardware recovery.
