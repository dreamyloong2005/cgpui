"""Single-column tracks, host multicolumn projection and ordered red/green ink."""
from typing import NamedTuple


class Host(NamedTuple):
    width: int
    page: int
    gap: int
    hidden: bool
    prefix: int
    overlay: list


class Block(NamedTuple):
    width: int
    height: int
    monolith: bool
    force: bool
    # Full-height solid backgrounds in paint order, including any nested one.
    fills: list


class Case(NamedTuple):
    host: Host
    expected: dict


def measure(host, blocks, *, height, cap, center, clip_x, clip_y):
    width, page, _, _, prefix, _ = host
    rows = [b.height for b in blocks]
    total = sum(rows)
    used = height if height is not None else total
    if cap is not None:
        used = min(used, cap)
    source = (used - total) // 2 if center else 0
    cursor = prefix + source
    forced, items, clips, rects = [], [], [], []
    if prefix:
        rects.append([0, 0, 0, width, prefix, 1])
    for i, box in enumerate(blocks):
        if box.force:
            forced.append(i)
        items.append([0, source, box.width, box.height])
        # Keep the first track's negative alignment on the first column.
        # Size-contained blocks try a fresh column before graphical slicing.
        if cursor >= 0 and (box.force or ((box.monolith or box.height <= page)
                                         and cursor % page + box.height > page)):
            cursor += -cursor % page
        end = cursor + box.height
        visible = min(end, prefix + cap) if clip_y else end
        col = max(cursor // page, 0)
        y = cursor
        while y < visible:
            at = y - col * page
            h = min(visible - y, page - at)
            w = min(box.width, width) if clip_x else box.width
            clips.append([i, 0, source + y - cursor, w, h, col, at])
            for size, green in box.fills:
                rects.append([col, 0, at, min(size, w), h, green])
            y += h
            col += 1
        cursor = end
        source += box.height
    extent = used if height is not None else cursor - prefix
    if cap is not None:
        extent = min(extent, cap)
    overflow = extent if clip_y else max(extent, cursor - prefix)
    return Case(host, dict(size=[width, used], columns=(prefix + overflow + page - 1) // page,
                           extent=extent, overflow=overflow, rows=rows, forced=forced,
                           items=items, clips=clips, rects=rects))


def compare(case, row):
    host, expected = case
    # Missing ink exposes either red or white. Both differ from the
    # reference inside the square. No ink is allowed beyond it.
    green = set()

    def paint(x, y, w, h, color):
        if not host.hidden and not (0 <= x < x + w <= 100 and 0 <= y < y + h <= 100):
            raise ValueError("paint outside the reference")
        points = ((i, j) for i in range(max(x, 0), min(x + w, 100))
                  for j in range(max(y, 0), min(y + h, 100)))
        (green.update if color else green.difference_update)(points)

    def integral(v):
        return type(v) is int or (type(v) is float and v.is_integer())

    for name, value in expected.items():
        actual = row.get(name)
        if isinstance(value, list):
            nested = name in ("clips", "items", "rects")
            valid = isinstance(actual, list) and all(
                isinstance(a, list) and all(map(integral, a)) if nested else integral(a) for a in actual)
        else:
            valid = integral(actual)
        if not valid or (name != "rects" and actual != value):
            raise ValueError(f"expected {name} {value}")
    count = int(row["columns"])
    pitch = host.width + host.gap
    if host.gap:
        # Rules only separate generated columns, not all declared slots.
        for col in range(1, count):
            paint(col * pitch - host.gap, 0, host.gap, host.page, 1)
    for rect in row["rects"]:
        col, x, y, w, h, color = map(int, rect)
        if not 0 <= col < count or color not in (0, 1) or min(w, h) <= 0:
            raise ValueError("invalid fragment paint")
        paint(col * pitch + x, y, w, h, color)
    if host.overlay:
        paint(*host.overlay, 1)
    missing = 10000 - len(green)
    if not missing and row["rects"] != expected["rects"]:
        raise ValueError(f"expected ordered paint {expected['rects']}")
    return missing
