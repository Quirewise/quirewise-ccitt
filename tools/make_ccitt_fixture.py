#!/usr/bin/env python3
"""Generates the CCITT fixtures used by ccitt_test.c.

Requires Pillow (development only; the runtime has no external dependency).
Writes next to this script's data directory:

  scan.g4   raw ITU-T T.6 bytes produced by Pillow's Group 4 TIFF encoder
  scan.pbm  expected pixels as binary PBM (P4, 1 = black)

Run from the repository root:

  python tools/make_ccitt_fixture.py
"""

from __future__ import annotations

import pathlib
import struct

from PIL import Image, ImageDraw

HERE = pathlib.Path(__file__).resolve().parent
DATA = HERE.parent / "tests" / "data" / "ccitt"
WIDTH = 320
HEIGHT = 240


def draw_sample() -> Image.Image:
    image = Image.new("1", (WIDTH, HEIGHT), 1)  # 1 = white in mode "1"
    draw = ImageDraw.Draw(image)
    draw.rectangle((10, 10, WIDTH - 10, HEIGHT - 10), outline=0)
    draw.text((24, 30), "Quirewise CCITT / G4 fixture", fill=0)
    for index in range(18):
        y = 60 + index * 9
        draw.line((24, y, 40 + (index * 37) % 240, y), fill=0)
    draw.ellipse((210, 170, 300, 220), outline=0)
    draw.line((24, 210, 300, 210), fill=0, width=3)
    return image


def strip_payload(path: pathlib.Path) -> tuple[bytes, int]:
    data = path.read_bytes()
    if data[:2] not in (b"II", b"MM"):
        raise SystemExit("not a TIFF")
    endian = "<" if data[:2] == b"II" else ">"
    (offset,) = struct.unpack_from(endian + "I", data, 4)
    entries = struct.unpack_from(endian + "H", data, offset)[0]
    offsets = []
    counts = []
    compression = None
    for index in range(entries):
        entry = offset + 2 + index * 12
        tag, field_type, count, value = struct.unpack_from(
            endian + "HHII", data, entry
        )
        if tag == 273:  # StripOffsets
            offsets.append(value)
        elif tag == 279:  # StripByteCounts
            counts.append(value)
        elif tag == 259:  # Compression
            compression = value
    if compression != 4:
        raise SystemExit("expected Group 4 compression, got %r" % (compression,))
    return data[offsets[0]: offsets[0] + counts[0]], offsets[0]


def main() -> None:
    DATA.mkdir(parents=True, exist_ok=True)
    image = draw_sample()
    tiff = DATA / "scan.tif"
    image.save(tiff, compression="group4")
    payload, _ = strip_payload(tiff)
    (DATA / "scan.g4").write_bytes(payload)
    # Pixel fixture in the PBM convention: 1 = black.
    pixels = bytearray()
    for y in range(HEIGHT):
        row = bytearray((WIDTH + 7) // 8)
        for x in range(WIDTH):
            if image.getpixel((x, y)) == 0:
                row[x // 8] |= 0x80 >> (x % 8)
        pixels += row
    (DATA / "scan.pbm").write_bytes(
        b"P4\n%d %d\n" % (WIDTH, HEIGHT) + bytes(pixels)
    )
    print("wrote %s (%d bytes), %s" % (DATA / "scan.g4", len(payload),
                                       DATA / "scan.pbm"))


if __name__ == "__main__":
    main()
