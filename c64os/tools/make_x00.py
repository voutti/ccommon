#!/usr/bin/env python3
"""Wrap a C64 file in a PC64 header (.P00 for PRG, .S00 for SEQ).

Usage: make_x00.py [--type prg|seq] SOURCE C64NAME

The 26-byte header is "C64File\\0", the C64 filename (at most 16 ASCII
bytes, zero padded) and a zero REL record size. The output is written next
to SOURCE with the suffix .P00 or .S00. A PRG must start with its two-byte
load address.

Replaces make_p00.py (default --type prg) and make_s00.py (--type seq).
"""
import argparse
from pathlib import Path

SUFFIX = {'prg': '.P00', 'seq': '.S00'}


def pc64_header(name: str) -> bytes:
    try:
        encoded = name.encode('ascii')
    except UnicodeEncodeError:
        raise SystemExit('C64 filename must be ASCII') from None
    if len(encoded) > 16:
        raise SystemExit('C64 filename must be at most 16 ASCII bytes')
    return b'C64File\0' + encoded.ljust(16, b'\0') + b'\0\0'


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--type', choices=SUFFIX, default='prg',
                        help='file type: prg -> .P00 (default), seq -> .S00')
    parser.add_argument('source', type=Path, help='file to wrap')
    parser.add_argument('name', help='C64 filename stored in the header')
    args = parser.parse_args()

    payload = args.source.read_bytes()
    if args.type == 'prg' and len(payload) < 2:
        raise SystemExit('Input must be a PRG containing its two-byte load address')

    out = args.source.with_suffix(SUFFIX[args.type])
    out.write_bytes(pc64_header(args.name) + payload)
    print(f'Created {out}')


if __name__ == '__main__':
    main()
