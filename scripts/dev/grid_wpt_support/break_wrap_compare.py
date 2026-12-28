"""Check an exact horizontal half-pixel lattice without rounding native paint."""


def integer(n):
    return type(n) is int or (type(n) is float and n.is_integer())


def half(n):
    return type(n) is int or (type(n) is float and (2 * n).is_integer())


def compare(expected, row):
    # All heights, page indices and source offsets are integral. Reject
    # any off-lattice value before converting native coordinates to bins.
    for name in ("columns", "orphans", "widows", "extent", "overflow"):
        if not integer(row.get(name)) or row[name] != expected[name]:
            raise ValueError(f"expected {name} {expected[name]}")
    for name in ("tracks", "rows", "items", "lines"):
        actual = row.get(name)
        if (not isinstance(actual, list) or actual != expected[name] or
                not all(all(map(half, n)) if isinstance(n, list) else half(n) for n in actual)):
            raise ValueError(f"expected {name} {expected[name]}")
    green = set()
    area = 0
    for name in ("rects", "fills"):
        if not isinstance(row.get(name), list):
            raise ValueError(f"missing {name}")
        for rect in row[name]:
            if not isinstance(rect, list) or len(rect) != 7:
                raise ValueError("invalid fragment")
            item, source, page, x, y, w, h = rect
            if (not all(map(integer, (item, source, page, y, h))) or not half(x) or not half(w) or
                    not 0 <= page < row["columns"] or not 0 <= x < x + w <= 100 // row["columns"] or
                    not 0 <= y < y + h <= 100):
                raise ValueError(f"invalid half-pixel fragment {rect}")
            left = int(2 * x) + int(page) * (200 // int(row["columns"]))
            area += int(2 * w) * int(h)
            green.update((i, j) for i in range(left, left + int(2 * w)) for j in range(int(y), int(y + h)))
    if len(green) != 20000:
        # Count CSS pixels with any uncovered half, not rounded areas.
        return len({(x // 2, y) for x in range(200) for y in range(100) if (x, y) not in green})
    if area != len(green):
        raise ValueError("overlapping fragments or fills")
    for name in ("rects", "fills"):
        if sorted(row[name]) != sorted(expected[name]):
            raise ValueError(f"expected {name} with source owners {expected[name]}")
    return 0
