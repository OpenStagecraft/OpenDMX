#!/usr/bin/env python3
"""Program a model-specific installation image through its OpenOCD setup."""
import argparse
from pathlib import Path
import shlex
import subprocess

from model import get_profile, validate_layout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--model', required=True)
    parser.add_argument('--image', required=True, type=Path)
    parser.add_argument('--swd-khz', type=int, default=1000)
    parser.add_argument('--dry-run', action='store_true')
    args = parser.parse_args()
    try:
        profile = get_profile(args.model)
        validate_layout(profile)
        image = args.image.resolve(strict=True)
        if not image.is_file() or any(ch in str(image) for ch in '{}\\\r\n'):
            raise ValueError('Image must be a regular file with a Tcl-safe path')
        if not 1 <= args.swd_khz <= 10000:
            raise ValueError('SWD speed must be between 1 and 10000 kHz')
        command = ['openocd', '-f', profile['openocd_interface'], '-f', profile['openocd_target'],
                   '-c', f'set swd_khz {args.swd_khz}; set image {{{image}}}',
                   '-f', profile['openocd_program_script']]
    except (OSError, ValueError) as error:
        parser.error(str(error))
    if args.dry_run:
        print(shlex.join(command))
    else:
        subprocess.run(command, check=True)


if __name__ == '__main__':
    main()
