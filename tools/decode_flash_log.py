#!/usr/bin/env python3
"""Convert a BOOTSEL flash dump to matching HID-event CSV and readable TXT."""

import argparse
import csv
import struct
import sys
from dataclasses import dataclass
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


# USB HID Usage IDs 0x04..0x1D are A..Z.
LETTERS = {
    hid: chr(ord("a") + hid - 0x04)
    for hid in range(0x04, 0x1E)
}

UNSHIFTED = {
    0x1E: "1", 0x1F: "2", 0x20: "3", 0x21: "4", 0x22: "5",
    0x23: "6", 0x24: "7", 0x25: "8", 0x26: "9", 0x27: "0",

    0x2C: " ",
    0x2D: "-",
    0x2E: "=",
    0x2F: "[",
    0x30: "]",
    0x31: "\\",
    0x33: ";",
    0x34: "'",
    0x35: "`",
    0x36: ",",
    0x37: ".",
    0x38: "/",
}

SHIFTED = {
    0x1E: "!", 0x1F: "@", 0x20: "#", 0x21: "$", 0x22: "%",
    0x23: "^", 0x24: "&", 0x25: "*", 0x26: "(", 0x27: ")",

    0x2C: " ",
    0x2D: "_",
    0x2E: "+",
    0x2F: "{",
    0x30: "}",
    0x31: "|",
    0x33: ":",
    0x34: '"',
    0x35: "~",
    0x36: "<",
    0x37: ">",
    0x38: "?",
}

SPECIAL_NAMES = {
    0x28: "ENTER",
    0x29: "ESC",
    0x2A: "BACKSPACE",
    0x2B: "TAB",
    0x39: "CAPSLOCK",
    0x3A: "F1",
    0x3B: "F2",
    0x3C: "F3",
    0x3D: "F4",
    0x3E: "F5",
    0x3F: "F6",
    0x40: "F7",
    0x41: "F8",
    0x42: "F9",
    0x43: "F10",
    0x44: "F11",
    0x45: "F12",
    0x4A: "HOME",
    0x4B: "PAGEUP",
    0x4C: "DELETE",
    0x4D: "END",
    0x4E: "PAGEDOWN",
    0x4F: "RIGHT",
    0x50: "LEFT",
    0x51: "DOWN",
    0x52: "UP",
}

# HID keyboard modifier byte:
# bit 0 LCtrl, bit 1 LShift, bit 2 LAlt, bit 3 LGUI,
# bit 4 RCtrl, bit 5 RShift, bit 6 RAlt, bit 7 RGUI.
CTRL_MASK  = 0x01 | 0x10
SHIFT_MASK = 0x02 | 0x20
ALT_MASK   = 0x04 | 0x40
GUI_MASK   = 0x08 | 0x80


@dataclass
class OutputItem:
    text: str
    editable: bool


def parse_number(value: str) -> int:
    """Accept values such as 0x04, 04, or 4."""
    value = str(value).strip()
    if value.lower().startswith("0x"):
        return int(value, 16)

    try:
        return int(value, 10)
    except ValueError:
        return int(value, 16)


def key_to_text(hid: int, shift: bool, caps_lock: bool):
    """Return ordinary text for a HID key, or None for a non-text key."""
    if hid in LETTERS:
        char = LETTERS[hid]

        # For letters, Shift and Caps Lock combine using XOR:
        # Caps ON + Shift pressed => lowercase.
        uppercase = caps_lock ^ shift
        return char.upper() if uppercase else char

    if hid in UNSHIFTED:
        return SHIFTED[hid] if shift else UNSHIFTED[hid]

    if hid == 0x28:  # Enter
        return "\n"

    if hid == 0x2B:  # Tab
        return "\t"

    return None


def key_name(hid: int, shift: bool, caps_lock: bool) -> str:
    text = key_to_text(hid, shift, caps_lock)

    if text == "\n":
        return "ENTER"
    if text == "\t":
        return "TAB"
    if text is not None:
        return text.upper() if text.isalpha() else text

    return SPECIAL_NAMES.get(hid, f"HID_0x{hid:02X}")


def chord_name(hid: int, modifiers: int, caps_lock: bool) -> str:
    parts = []

    if modifiers & CTRL_MASK:
        parts.append("CTRL")
    if modifiers & ALT_MASK:
        parts.append("ALT")
    if modifiers & GUI_MASK:
        parts.append("GUI")
    if modifiers & SHIFT_MASK:
        parts.append("SHIFT")

    shift = bool(modifiers & SHIFT_MASK)
    parts.append(key_name(hid, shift, caps_lock))

    return "<" + "+".join(parts) + ">"


def decode_csv(input_path: str) -> str:
    caps_lock = False
    output = []

    with open(input_path, newline="", encoding="utf-8-sig") as f:
        reader = csv.DictReader(f)

        required = {"event", "hid", "modifiers"}
        missing = required - set(reader.fieldnames or [])
        if missing:
            raise ValueError(
                "CSV is missing required column(s): "
                + ", ".join(sorted(missing))
            )

        for row in reader:
            if row["event"].strip().lower() != "press":
                continue

            hid = parse_number(row["hid"])
            modifiers = parse_number(row["modifiers"])

            # The CSV may log the modifier itself as a HID keypress (E0..E7).
            # Do not print it separately; use the modifier bitmask instead.
            if 0xE0 <= hid <= 0xE7:
                continue

            # Caps Lock changes persistent keyboard state.
            if hid == 0x39:
                caps_lock = not caps_lock
                continue

            # Backspace:
            # If the immediately previous output item is ordinary typed text,
            # edit it. If the previous item is a control chord/special token,
            # preserve <BACKSPACE>, because application-level behavior is unknown.
            if hid == 0x2A:
                if output and output[-1].editable:
                    item = output[-1]

                    if len(item.text) > 1:
                        item.text = item.text[:-1]
                    else:
                        output.pop()
                else:
                    output.append(OutputItem("<BACKSPACE>", False))

                continue

            ctrl = bool(modifiers & CTRL_MASK)
            alt = bool(modifiers & ALT_MASK)
            gui = bool(modifiers & GUI_MASK)
            shift = bool(modifiers & SHIFT_MASK)

            # Ctrl/Alt/GUI combinations can perform application-specific actions,
            # so keep them explicitly visible instead of pretending they typed text.
            if ctrl or alt or gui:
                output.append(
                    OutputItem(
                        chord_name(hid, modifiers, caps_lock),
                        False,
                    )
                )
                continue

            text = key_to_text(hid, shift, caps_lock)

            if text is not None:
                output.append(OutputItem(text, True))
            else:
                name = SPECIAL_NAMES.get(hid, f"HID_0x{hid:02X}")
                output.append(OutputItem(f"<{name}>", False))

    return "".join(item.text for item in output)


def main() -> None:
    """Decode one raw flash dump into sibling CSV and readable TXT files."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="512 KiB raw .bin from picotool save -r")
    args = parser.parse_args()
    source = args.input
    if source.suffix.lower() != ".bin":
        parser.error("input filename must end in .bin")

    csv_path = source.with_suffix(".csv")
    txt_path = source.with_suffix(".txt")
    try:
        events, invalid_pages = decode(source, csv_path)
        readable = decode_csv(csv_path)
        txt_path.write_text(readable, encoding="utf-8")
    except (OSError, ValueError) as exc:
        parser.exit(1, f"error: {exc}\n")

    print(f"wrote {events} events to {csv_path}; invalid pages: {invalid_pages}")
    print(f"wrote readable typing to {txt_path}")


if __name__ == "__main__":
    main()
