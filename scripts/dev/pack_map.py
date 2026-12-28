#!/usr/bin/env python3
"""Pack a trusted, licensed local z/x/y.png directory for lab_maps. No downloads."""

import argparse
import os
from pathlib import Path
import stat
from tempfile import TemporaryDirectory
from zipfile import LargeZipFile, ZIP_STORED, ZipFile, ZipInfo


TILE_LIMIT = 1024 * 1024
ENTRY_LIMIT = 65534
PNG_HEADER = b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\x01\0\0\0\x01\0"


def require_kind(path, kind):
    info = path.lstat()
    if (not kind(info.st_mode) or
            getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT):
        raise ValueError(f"unexpected entry or link: {path}")
    return info


def number(name, limit):
    if (not name.isascii() or not name.isdecimal() or len(name) > 7 or
            name != str(int(name)) or int(name) >= limit):
        raise ValueError(f"invalid XYZ coordinate: {name!r}")
    return int(name)


def inventory(root):
    require_kind(root, stat.S_ISDIR)
    files = []
    for zoom in root.iterdir():
        z = number(zoom.name, 21)
        require_kind(zoom, stat.S_ISDIR)
        for column in zoom.iterdir():
            x = number(column.name, 1 << z)
            require_kind(column, stat.S_ISDIR)
            for tile in column.iterdir():
                if len(files) >= ENTRY_LIMIT:
                    raise ValueError("too many tiles for a single ZIP32 archive")
                if not tile.name.endswith(".png"):
                    raise ValueError(f"expected y.png: {tile}")
                y = number(tile.name[:-4], 1 << z)
                size = require_kind(tile, stat.S_ISREG).st_size
                if not len(PNG_HEADER) < size <= TILE_LIMIT:
                    raise ValueError(f"invalid tile size: {tile}")
                files.append((z, x, y, tile, size))
    if not files:
        raise ValueError("empty tile set")
    return sorted(files)


def build(root, output, attribution):
    credit = attribution.encode("utf-8")
    if not attribution.strip() or not attribution.isprintable() or len(credit) > 65535:
        raise ValueError("expected a nonempty, printable attribution within 65535 UTF-8 bytes")
    if output.suffix != ".zip" or output.resolve().is_relative_to(root.resolve()):
        raise ValueError("choose a new .zip file outside the input directory")
    if os.path.lexists(output):
        raise FileExistsError(output)
    files = inventory(root)
    output.parent.mkdir(parents=True, exist_ok=True)
    # Stage on the same volume. A rejected tile cannot leave a partial
    # archive under the requested name. Never replace a concurrent writer.
    with TemporaryDirectory(dir=output.parent) as folder:
        staged = Path(folder) / "tiles.zip"
        with ZipFile(staged, "x", compression=ZIP_STORED, allowZip64=False) as archive:
            archive.comment = credit
            for z, x, y, tile, size in files:
                with tile.open("rb") as stream:
                    data = stream.read(TILE_LIMIT + 1)
                if len(data) != size or not data.startswith(PNG_HEADER):
                    raise ValueError(f"changed tile or missing 256 x 256 PNG header: {tile}")
                entry = ZipInfo(f"{z}/{x}/{y}.png")
                entry.create_system = 3
                archive.writestr(entry, data)
        os.link(staged, output)
    return len(files)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--attribution", required=True)
    args = parser.parse_args()
    try:
        count = build(args.root, args.output, args.attribution)
    except (OSError, ValueError, LargeZipFile) as error:
        parser.error(str(error))
    print(f"{args.output}: {count} XYZ tiles, {args.output.stat().st_size} bytes")


if __name__ == "__main__":
    main()
