#!/usr/bin/env python3
"""Create a deterministic, offline XYZ ZIP for lab_maps_archive_probe (no map data)."""

import argparse
from pathlib import Path
from struct import pack
from zipfile import ZIP_STORED, ZipFile, ZipInfo
from zlib import compress, crc32


def chunk(kind, data):
    return pack(">I", len(data)) + kind + data + pack(">I", crc32(kind + data))


def tile(z, x, y):
    # Position and zoom are independently observable in R, G and B.
    rgb = bytes((20 + 14 * x, 20 + 14 * y, 64 if z == 3 else 208))
    scanlines = (b"\0" + rgb * 256) * 256
    header = pack(">IIBBBBB", 256, 256, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
            chunk(b"IDAT", compress(scanlines, 9)) + chunk(b"IEND", b""))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="new .zip file")
    path = parser.parse_args().output
    path.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(path, "x", compression=ZIP_STORED, allowZip64=False) as archive:
        archive.comment = b"Synthetic XYZ test tiles, zooms 3 and 4"
        for z in (3, 4):
            for x in range(1 << z):
                for y in range(1 << z):
                    entry = ZipInfo(f"{z}/{x}/{y}.png")
                    entry.create_system = 3
                    archive.writestr(entry, tile(z, x, y))
    print(f"{path}: 320 XYZ tiles, {path.stat().st_size} bytes")


if __name__ == "__main__":
    main()
