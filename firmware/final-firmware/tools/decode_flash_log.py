#!/usr/bin/env python3
"""Convert a BOOTSEL picotool dump of the reserved flash region to CSV."""

import argparse
import csv
import struct
import sys
from pathlib import Path

LOG_BYTES = 512 * 1024
PAGE_BYTES = 256
RECORDS_PER_PAGE = 30
MAGIC = b"LOG1"
KINDS = ("press", "release", "connect", "disconnect")


def checksum(page_number: int, count: int, records: bytes) -> int:
    """Match the firmware's FNV-1a checksum over metadata and used records."""
    value = 2166136261
    for byte in struct.pack("<II", page_number, count) + records:
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return value


def decode(source: Path, destination: Path) -> tuple[int, int]:
    """Write valid flash records to CSV and count invalid programmed pages."""
    data = source.read_bytes()
    if len(data) != LOG_BYTES:
        raise ValueError(f"expected {LOG_BYTES} bytes, got {len(data)}")

    events = invalid_pages = 0
    with destination.open("w", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(("page", "slot", "pico_ms", "event", "hid", "modifiers"))
        for page_index in range(LOG_BYTES // PAGE_BYTES):
            page = data[page_index * PAGE_BYTES:(page_index + 1) * PAGE_BYTES]
            if page == b"\xff" * PAGE_BYTES:
                continue
            magic, number, count, stored_checksum = struct.unpack_from("<4sIII", page)
            records = page[16:16 + count * 8]
            if (magic != MAGIC or number != page_index or
                    not 1 <= count <= RECORDS_PER_PAGE or
                    stored_checksum != checksum(number, count, records)):
                invalid_pages += 1
                print(f"warning: invalid or interrupted page {page_index}", file=sys.stderr)
                continue
            for slot in range(count):
                timestamp, keycode, modifiers, kind, marker = struct.unpack_from(
                    "<IBBBB", records, slot * 8)
                if kind >= len(KINDS) or marker != 0xA5:
                    invalid_pages += 1
                    print(f"warning: invalid record on page {page_index}", file=sys.stderr)
                    break
                writer.writerow((page_index, slot, timestamp, KINDS[kind],
                                 f"0x{keycode:02X}", f"0x{modifiers:02X}"))
                events += 1
    return events, invalid_pages


def main() -> None:
    """Parse paths, decode a raw flash dump, and report the result."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="512 KiB raw .bin from picotool save -r")
    parser.add_argument("output", type=Path, help="CSV file to create")
    args = parser.parse_args()
    try:
        events, invalid_pages = decode(args.input, args.output)
    except (OSError, ValueError) as exc:
        parser.exit(1, f"error: {exc}\n")
    print(f"wrote {events} events to {args.output}; invalid pages: {invalid_pages}")


if __name__ == "__main__":
    main()
