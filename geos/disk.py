"""Create GEOS disk images and install sequential GEOS Convert files."""

import argparse
import os
from pathlib import Path
import stat
import struct
import tempfile

DISK_SIZE = 174848
D81_SIZE = 819200


## @brief Return the sector count for a standard D64 track.
# @param track Valid track number, 1-35; validation is the caller's responsibility.
# @return Sector count for the track's density zone.
def _sectors(track: int) -> int:
    if track <= 17:
        return 21
    if track <= 24:
        return 19
    if track <= 30:
        return 18
    return 17


## @brief Validate a D64/D81 sector address and calculate its byte offset.
# @param track One-based track number.
# @param sector Zero-based sector number.
# @param image_size Standard D64 or D81 size, without an error table.
# @return Byte offset of the 256-byte sector.
# @exception ValueError Unsupported image size or invalid track/sector.
def sector_offset(track: int, sector: int, image_size: int = DISK_SIZE) -> int:
    if image_size == D81_SIZE:
        if (
            type(track) is not int or not 1 <= track <= 80
            or type(sector) is not int or not 0 <= sector < 40
        ):
            raise ValueError(f"Invalid D81 sector {track}/{sector}.")
        return ((track - 1) * 40 + sector) * 256
    if image_size != DISK_SIZE:
        raise ValueError("Unsupported disk image size.")
    if (
        type(track) is not int or not 1 <= track <= 35
        or type(sector) is not int or not 0 <= sector < _sectors(track)
    ):
        raise ValueError(f"Invalid D64 sector {track}/{sector}.")
    return (sector + sum(_sectors(t) for t in range(1, track))) * 256


## @brief Locate a track's free-sector count and bitmap in the disk BAM.
# @param track Valid one-based track for the selected format.
# @param image_size Standard D64 or D81 size.
# @return Byte offset of the track's BAM entry.
def _bam_entry(track: int, image_size: int) -> int:
    if image_size == D81_SIZE:
        # 1581 has two BAM sectors, each with forty six-byte track entries.
        sector = 1 if track <= 40 else 2
        return sector_offset(40, sector, image_size) + 16 + ((track - 1) % 40) * 6
    return sector_offset(18, 0) + track * 4


## @brief Create an empty GEOS-formatted 35-track D64 with directory/border sectors.
# @return Mutable image labelled HELLO GEOS with disk ID 01.
# @note Contains no GEOS boot files; intended as an application storage disk.
def blank_d64() -> bytearray:
    disk = bytearray(DISK_SIZE)
    bam = sector_offset(18, 0)
    disk[bam:bam + 4] = bytes([18, 1, 0x41, 0])
    for track in range(1, 36):
        entry = bam + track * 4
        disk[entry] = _sectors(track)
        for sector in range(_sectors(track)):
            disk[entry + 1 + (sector >> 3)] |= 1 << (sector & 7)
    disk[bam + 18 * 4] -= 3
    disk[bam + 18 * 4 + 1] &= ~7
    disk[bam + 0x90:bam + 0xab] = b"\xa0" * 27
    for offset, text in (
        (0x90, b"HELLO GEOS"),
        (0xa2, b"01"),
        (0xa5, b"2A"),
        (0xad, b"GEOS format V1.0"),
    ):
        disk[bam + offset:bam + offset + len(text)] = text
    disk[bam + 0xab:bam + 0xad] = bytes([18, 2])
    disk[sector_offset(18, 1) + 1] = 0xff
    disk[sector_offset(18, 2) + 1] = 0xff
    return disk


## @brief Create an empty GEOS-formatted 80-track D81 with directory/border sectors.
# @return Mutable 819200-byte image labelled HELLO GEOS with disk ID 01.
# @note Contains no GEOS boot files; intended as an application storage disk.
def blank_d81() -> bytearray:
    disk = bytearray(D81_SIZE)
    header = sector_offset(40, 0, D81_SIZE)
    disk[header:header + 4] = bytes([40, 3, 0x44, 0])
    disk[header + 4:header + 29] = b"\xa0" * 25
    for offset, text in (
        (4, b"HELLO GEOS"),
        (22, b"01"),
        (25, b"3D"),
        (0xad, b"GEOS format V1.0"),
    ):
        disk[header + offset:header + offset + len(text)] = text
    disk[header + 0xab:header + 0xad] = bytes([40, 4])
    for sector, link in ((1, (40, 2)), (2, (0, 0xff))):
        bam = sector_offset(40, sector, D81_SIZE)
        disk[bam:bam + 8] = bytes([*link, 0x44, 0xbb, ord("0"), ord("1"), 0xc0, 0])
    for track in range(1, 81):
        entry = _bam_entry(track, D81_SIZE)
        disk[entry:entry + 6] = bytes([40, 0xff, 0xff, 0xff, 0xff, 0xff])
    entry = _bam_entry(40, D81_SIZE)
    disk[entry] -= 5
    disk[entry + 1] &= ~0x1f
    disk[sector_offset(40, 3, D81_SIZE) + 1] = 0xff
    disk[sector_offset(40, 4, D81_SIZE) + 1] = 0xff
    return disk


## @brief Install a sequential GEOS application in a copied D64 or D81 image.
# @param image Standard disk image without an error table; never modified in place.
# @param cvt Sequential application CVT with a nonempty payload.
# @param disk_name Optional 1-16-character uppercase ASCII label; None preserves it.
# @return New immutable image containing the application and updated BAM/directory.
# @exception ValueError Invalid format/address/label, cyclic directory, duplicate
# application, full directory or insufficient free sectors.
# @note Preserves existing files and reserves the directory track from allocation.
def install_cvt(
    image: bytes | bytearray, cvt: bytes | bytearray, *, disk_name: str | None = None,
) -> bytes:
    if not isinstance(image, (bytes, bytearray)) or len(image) not in (DISK_SIZE, D81_SIZE):
        raise ValueError("Expected a standard 35-track D64 or 80-track D81 without an error table.")
    if (
        not isinstance(cvt, (bytes, bytearray)) or len(cvt) <= 508
        or cvt[30:58] != b"PRG formatted GEOS file V1.0"
        or cvt[0] != 0x83 or cvt[21] != 0 or cvt[22] != 6
    ):
        raise ValueError("Expected a sequential GEOS application CVT.")
    disk = bytearray(image)
    image_size = len(disk)
    is_d81 = image_size == D81_SIZE
    directory_track = 40 if is_d81 else 18
    track_count = 80 if is_d81 else 35
    disk_format = "D81" if is_d81 else "D64"
    header = sector_offset(directory_track, 0, image_size)
    if disk_name is not None:
        if (
            not isinstance(disk_name, str) or not 1 <= len(disk_name) <= 16
            or any(not ("A" <= char <= "Z" or "0" <= char <= "9" or char in " _-")
                   for char in disk_name)
        ):
            raise ValueError("Disk name must contain 1-16 uppercase ASCII letters, digits, spaces, _ or -.")
        name_offset = header + (4 if is_d81 else 0x90)
        disk[name_offset:name_offset + 16] = disk_name.encode("ascii").ljust(16, b"\xa0")
    name = cvt[3:19]
    track, sector = disk[header:header + 2]
    slot = None
    visited: set[int] = set()
    while track:
        offset = sector_offset(track, sector, image_size)
        if offset in visited:
            raise ValueError(f"{disk_format} directory contains a cycle.")
        visited.add(offset)
        for index in range(8):
            entry = offset + 2 + index * 32
            if disk[entry] & 7 == 0:
                if slot is None:
                    slot = entry
            elif disk[entry + 3:entry + 19] == name:
                raise ValueError("The GEOS application already exists on this disk.")
        track, sector = disk[offset:offset + 2]
    if slot is None:
        raise ValueError(f"No free directory entry on the {disk_format}.")

    ## @brief Reserve and clear one free sector outside the directory track.
    # @return Tuple of track, sector and byte offset in the working image.
    # @exception ValueError No eligible free sector remains.
    def allocate() -> tuple[int, int, int]:
        for t in range(1, track_count + 1):
            if t == directory_track:
                continue
            entry = _bam_entry(t, image_size)
            if disk[entry] == 0:
                continue
            for s in range(40 if is_d81 else _sectors(t)):
                byte = entry + 1 + (s >> 3)
                mask = 1 << (s & 7)
                if disk[byte] & mask:
                    disk[byte] &= ~mask
                    disk[entry] -= 1
                    offset = sector_offset(t, s, image_size)
                    disk[offset:offset + 256] = bytes(256)
                    return t, s, offset
        raise ValueError(f"Not enough free sectors on the {disk_format}.")

    header_track, header_sector, header_offset = allocate()
    disk[header_offset + 1] = 0xff
    disk[header_offset + 2:header_offset + 256] = cvt[254:508]
    payload = cvt[508:]
    first = None
    previous_offset = None
    for position in range(0, len(payload), 254):
        t, s, offset = allocate()
        if first is None:
            first = (t, s)
        if previous_offset is not None:
            disk[previous_offset:previous_offset + 2] = bytes([t, s])
        chunk = payload[position:position + 254]
        disk[offset + 1] = len(chunk) + 1
        disk[offset + 2:offset + 2 + len(chunk)] = chunk
        previous_offset = offset
    assert first is not None  # The CVT validation requires a non-empty payload.
    disk[slot:slot + 30] = cvt[:30]
    disk[slot + 1:slot + 3] = bytes(first)
    disk[slot + 19:slot + 21] = bytes([header_track, header_sector])
    struct.pack_into("<H", disk, slot + 28, 1 + (len(payload) + 253) // 254)
    return bytes(disk)


## @brief Install a CVT in an existing GEOS disk using an atomic file replacement.
# @param path Existing D64/D81 image path; symbolic links resolve to their target.
# @param cvt Sequential GEOS application CVT.
# @exception ValueError Invalid image format/GEOS signature or installation failure.
# @exception OSError Image read, temporary write or replacement failure.
# @note Preserves the label and file mode; errors before replacement leave the
# original image intact. Existing applications with the same name are rejected.
def install_cvt_in_place(path: Path, cvt: bytes | bytearray) -> None:
    path = path.resolve()
    image = path.read_bytes()
    if len(image) not in (DISK_SIZE, D81_SIZE):
        raise ValueError("Expected a standard 35-track D64 or 80-track D81 without an error table.")
    header = sector_offset(40 if len(image) == D81_SIZE else 18, 0, len(image))
    if image[header + 0xad:header + 0xbd] != b"GEOS format V1.0":
        raise ValueError("Copy destination is not a GEOS-formatted disk image.")
    updated = install_cvt(image, cvt)
    mode = stat.S_IMODE(path.stat().st_mode)
    with tempfile.TemporaryDirectory(prefix=f".{path.name}-", dir=path.parent) as temporary:
        replacement = Path(temporary) / path.name
        with replacement.open("wb") as output:
            os.fchmod(output.fileno(), mode)
            output.write(updated)
            output.flush()
            os.fsync(output.fileno())
        os.replace(replacement, path)


## @brief Install a CVT in a copied base, a new blank disk or an explicit in-place image.
# @note Base copies never overwrite their source; reports failures through argparse.
def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="sequential GEOS Convert file")
    parser.add_argument("output", type=Path, help="output disk image (D64 by default)")
    parser.add_argument("base", nargs="?", type=Path, help="existing D64 or D81 disk to copy")
    parser.add_argument("--blank-format", choices=("d64", "d81"),
                        help="create a blank GEOS disk instead of copying a base (default: d64)")
    parser.add_argument("--disk-name", help="output disk label (1-16 uppercase ASCII characters)")
    parser.add_argument("--in-place", action="store_true",
                        help="install in the existing GEOS output image without changing its label")
    args = parser.parse_args()
    try:
        if args.in_place:
            if args.base or args.blank_format or args.disk_name is not None:
                raise ValueError("--in-place cannot be combined with a base disk, --blank-format or --disk-name.")
            install_cvt_in_place(args.output, args.input.read_bytes())
            return
        if args.base and args.blank_format:
            raise ValueError("--blank-format cannot be combined with a base disk.")
        if args.base and args.output.resolve() == args.base.resolve():
            raise ValueError("Output must differ from the original base disk.")
        if args.base:
            image = args.base.read_bytes()
        else:
            image = blank_d81() if args.blank_format == "d81" else blank_d64()
        args.output.write_bytes(install_cvt(
            image, args.input.read_bytes(), disk_name=args.disk_name,
        ))
    except (OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
