#!/usr/bin/env python3
"""Create synthetic uncompressed MVT v2 XYZ tiles for the offline map probe."""

import argparse
from pathlib import Path


def varint(value):
    result = bytearray()
    while value >= 128:
        result.append(128 | (value & 127))
        value >>= 7
    result.append(value)
    return bytes(result)


def field(number, value):
    if isinstance(value, int):
        return varint(number << 3) + varint(value)
    return varint((number << 3) | 2) + varint(len(value)) + value


def geometry(kind, paths, extent):
    result = bytearray()
    x = y = 0
    for path in paths:
        # Multipoints need just one MoveTo. Lines and rings start with
        # MoveTo(1), then consume all remaining vertices in one LineTo.
        result += varint(((len(path) if kind == 1 else 1) << 3) | 1)
        for index, (u, v) in enumerate(path):
            if index == 1 and kind != 1:
                result += varint(((len(path) - 1) << 3) | 2)
            px, py = u * extent // 256, v * extent // 256
            for delta in (px - x, py - y):
                result += varint((delta << 1) ^ (delta >> 31))
            x, y = px, py
        if kind == 3:
            result += varint(15)  # ClosePath(1) does not move the cursor.
    return bytes(result)


def layer(name, kind, paths, extent, properties):
    keys = values = tags = b""
    indices = {}
    for index, (key, value) in enumerate(properties.items()):
        keys += field(3, key.encode())
        if value not in indices:
            indices[value] = len(indices)
            values += field(4, field(5, value) if isinstance(value, int) else field(1, value.encode()))
        tags += varint(index) + varint(indices[value])
    feature = (field(1, kind) + field(2, tags) + field(3, kind)
               + field(4, geometry(kind, paths, extent)))
    # The dictionary follows its consumer. Protobuf fields need not be ordered.
    return field(3, field(15, 2) + field(1, name) + field(2, feature) + keys + values + field(5, extent))


def tile(z, x, y):
    extent = 8192 if (x + y) % 2 else 4096
    xy = {"x": x, "y": y}
    shore = "east" if x < 1 << (z - 1) else "west"
    ports = [[(128, 160), (192, 64)]]
    routes = [[(-8, 160), (264, 160)]]
    land = [[(16, 16), (240, 16), (240, 240), (16, 240)],
            [(64, 64), (64, 112), (112, 112), (112, 64)]]
    # Deliberately put the polygon last to distinguish style order from file order.
    return (layer(b"ports", 1, ports, extent, xy)
            + layer(b"routes", 2, routes, extent, xy)
            + layer(b"land", 3, land, extent, dict(xy, shore=shore)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="new XYZ directory (must not exist)")
    root = parser.parse_args().output
    size = 0
    try:
        root.mkdir(parents=True, exist_ok=False)
        for z in (3, 4):
            for x in range(1 << z):
                column = root / str(z) / str(x)
                column.mkdir(parents=True)
                for y in range(1 << z):
                    with (column / f"{y}.mvt").open("xb") as stream:
                        size += stream.write(tile(z, x, y))
    except OSError as error:
        parser.error(str(error))
    print(f"320 uncompressed MVT tiles, {size} bytes")


if __name__ == "__main__":
    main()
