"""Package a raw oscar64 GEOS binary as a sequential Convert file."""

import argparse
from datetime import datetime
from pathlib import Path
import re
import struct

BLOCK_SIZE = 254
LOAD_ADDRESS = 0x0400
MEMORY_END = 0x6000


## @brief Package a validated raw oscar64 application as a sequential GEOS CVT.
# @param payload Nonempty binary starting with SEI/CLD at $0400, ending below $6000.
# @param name GEOS filename, 1-16 ASCII letters, digits, spaces, underscores or hyphens.
# @param icon Optional 63-byte raw 24x21 icon; None generates an outlined icon.
# @param version File-info version, 1-6 ASCII letters, digits, dots, underscores or hyphens.
# @param description Up to 95 printable ASCII characters; None uses a generated note.
# @param modified Local modification timestamp in YYYY-MM-DDTHH:MM format.
# @param target Platform/display mode: "c64" or "c128-80".
# @param author Up to 62 printable ASCII characters; defaults to an empty field.
# @return Immutable directory block, info block and payload concatenated in CVT order.
# @exception ValueError Invalid payload, icon or metadata.
def make_cvt(
    payload: bytes | bytearray, name: str = "HELLO WORLD",
    icon: bytes | bytearray | None = None,
    *, version: str = "0.1", description: str | None = None,
    modified: str = "2026-01-01T00:00",
    target: str = "c64",
    author: str = "",
) -> bytes:
    if not isinstance(payload, (bytes, bytearray)) or not payload:
        raise ValueError("Expected a non-empty raw GEOS binary.")
    if re.fullmatch(r"[A-Za-z0-9 _-]{1,16}", name) is None:
        raise ValueError(
            "GEOS filename must contain 1-16 ASCII letters, digits, spaces, _ or -."
        )
    if icon is not None and (not isinstance(icon, (bytes, bytearray)) or len(icon) != 63):
        raise ValueError("Expected exactly 63 raw bytes for a 24x21 GEOS icon.")
    if LOAD_ADDRESS + len(payload) > MEMORY_END:
        raise ValueError("Expected a GEOS payload ending below $6000.")
    if payload[:2] != b"\x78\xd8":
        raise ValueError("Expected the GEOS SEI/CLD entry point at $0400.")
    if target not in ("c64", "c128-80"):
        raise ValueError("Target must be c64 or c128-80.")
    if not isinstance(version, str) or re.fullmatch(r"[A-Za-z0-9._-]{1,6}", version) is None:
        raise ValueError("Version must contain 1-6 ASCII letters, digits, ., _ or -.")
    if not isinstance(author, str) or re.fullmatch(r"[\x20-\x7e]{0,62}", author) is None:
        raise ValueError("Author must contain at most 62 printable ASCII characters.")
    if description is None:
        description = f"{name} built with oscar64."
    if not isinstance(description, str) or re.fullmatch(r"[\x20-\x7e]{0,95}", description) is None:
        raise ValueError("Description must contain at most 95 printable ASCII characters.")
    if not isinstance(modified, str) or re.fullmatch(r"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}", modified) is None:
        raise ValueError("Modified timestamp must be YYYY-MM-DDTHH:MM.")
    try:
        timestamp = datetime.fromisoformat(modified)
    except ValueError:
        raise ValueError("Modified timestamp must be a valid YYYY-MM-DDTHH:MM.") from None

    directory = bytearray(BLOCK_SIZE)
    directory[0] = 0x83
    directory[3:19] = b"\xa0" * 16
    encoded_name = name.encode("ascii")
    directory[3:3 + len(encoded_name)] = encoded_name
    directory[22] = 6
    directory[23:28] = bytes([
        timestamp.year % 100, timestamp.month, timestamp.day, timestamp.hour, timestamp.minute
    ])
    struct.pack_into("<H", directory, 28, 1 + (len(payload) + BLOCK_SIZE - 1) // BLOCK_SIZE)
    signature = b"PRG formatted GEOS file V1.0"
    directory[30:30 + len(signature)] = signature

    info = bytearray(BLOCK_SIZE)
    info[:3] = bytes([3, 21, 0xbf])
    if icon is None:
        for row in range(21):
            icon_row = b"\xff\xff\xff" if row in (0, 20) else b"\x80\x00\x01"
            info[3 + row * 3:6 + row * 3] = icon_row
    else:
        info[3:66] = icon
    info[66:69] = bytes([0x83, 6, 0])
    struct.pack_into(
        "<HHH", info, 69, LOAD_ADDRESS, LOAD_ADDRESS + len(payload) - 1, LOAD_ADDRESS
    )
    for offset, text in (
        (75, encoded_name[:12].ljust(12, b" ")),
        (87, version.encode("ascii")),
        (95, author.encode("ascii")),
        (158, description.encode("ascii")),
    ):
        info[offset:offset + len(text)] = text
    info[94] = 0xc0 if target == "c128-80" else 0x40
    return bytes(directory + info + payload)


## @brief Parse packaging options and write a CVT file from a raw binary.
# @note Reports input, validation and output errors through argparse.
def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="raw binary starting at $0400")
    parser.add_argument("output", type=Path, help="output GEOS Convert file")
    parser.add_argument("name", nargs="?", default="HELLO WORLD", help="GEOS filename")
    parser.add_argument("icon", nargs="?", type=Path, help="63-byte raw 24x21 disk icon")
    parser.add_argument("--version", default="0.1", help="application version (1-6 characters)")
    parser.add_argument("--author", default="", help="file-info author (up to 62 ASCII characters; default: empty)")
    parser.add_argument("--description", help="file-info description (up to 95 ASCII characters)")
    parser.add_argument("--modified", default="2026-01-01T00:00", help="local timestamp: YYYY-MM-DDTHH:MM")
    parser.add_argument("--target", choices=("c64", "c128-80"), default="c64",
                        help="application platform/display mode")
    args = parser.parse_args()
    try:
        icon = args.icon.read_bytes() if args.icon is not None else None
        args.output.write_bytes(make_cvt(
            args.input.read_bytes(), args.name, icon, version=args.version,
            description=args.description, modified=args.modified,
            target=args.target, author=args.author,
        ))
    except (OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
