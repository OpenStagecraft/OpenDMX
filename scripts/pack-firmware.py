#!/usr/bin/env python3
"""Package a starter application for web upload or first-time SWD install."""

import argparse
from pathlib import Path
import struct
import zlib


FLASH_BASE = 0x08000000
APP_BASE = 0x08002000
APP_CAPACITY = 118 * 1024
STAGING_RECORD = 0x0803D800
BOARD_ID = 0x46313037


def check_image(image, base, capacity):
    if not 0x150 <= len(image) <= capacity:
        raise ValueError(f"Image must be between 0x150 and {capacity} bytes")
    stack, entry = struct.unpack_from("<II", image)
    if not 0x20000000 < stack <= 0x20010000 or stack & 7:
        raise ValueError("Invalid initial stack pointer")
    if not entry & 1 or not base <= (entry & ~1) < base + len(image):
        raise ValueError(f"Image must be linked at 0x{base:08x}")


def hex_record(address, kind, data):
    record = bytes((len(data), address >> 8, address & 255, kind)) + data
    return ":" + (record + bytes((-sum(record) & 255,))).hex().upper() + "\n"


def install_hex(regions):
    upper = None
    for base, data in regions:
        for offset in range(0, len(data), 16):
            address = base + offset
            if address >> 16 != upper:
                upper = address >> 16
                yield hex_record(0, 4, upper.to_bytes(2, "big"))
            yield hex_record(address & 0xffff, 0, data[offset:offset + 16])
    yield hex_record(0, 1, b"")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("application", type=Path)
    parser.add_argument("--output", type=Path, help="Upload file, defaults to application.odn")
    parser.add_argument("--bootloader", type=Path)
    parser.add_argument("--install", type=Path, help="Also create an SWD installation HEX")
    args = parser.parse_args()
    if bool(args.install) != bool(args.bootloader):
        parser.error("--install and --bootloader must be used together")
    try:
        image = args.application.read_bytes()
        check_image(image, APP_BASE, APP_CAPACITY)
        if args.install:
            boot = args.bootloader.read_bytes()
            check_image(boot, FLASH_BASE, APP_BASE - FLASH_BASE)
    except (OSError, ValueError) as error:
        parser.error(str(error))

    output = args.output or args.application.with_suffix(".odn")
    output.write_bytes(struct.pack("<4sIII", b"ODN1", BOARD_ID, len(image), zlib.crc32(image)) + image)
    print(output)
    if args.install:
        # Erase any stale pending marker during a new SWD installation.
        regions = [(FLASH_BASE, boot), (APP_BASE, image), (STAGING_RECORD, b"\xff" * 18)]
        args.install.write_text("".join(install_hex(regions)), encoding="ascii")
        print(args.install)


if __name__ == "__main__":
    main()
