#!/usr/bin/env python3
"""Reject firmware images that occupy the radio coprocessor flash region."""

import argparse
from pathlib import Path
import sys


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("firmware", type=Path)
    parser.add_argument("radio_offset", type=lambda value: int(value, 0))
    args = parser.parse_args()
    size = args.firmware.stat().st_size
    if size > args.radio_offset:
        print(
            f"Firmware/radio overlap: image {size} bytes exceeds radio start "
            f"at {args.radio_offset} bytes by {size - args.radio_offset} bytes",
            file=sys.stderr,
        )
        return 1
    print(f"Firmware layout OK: {args.radio_offset - size} bytes before radio")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
