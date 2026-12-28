"""Compare positioned fragment geometry, paint order and the white reference surround."""


def integer(value):
    return type(value) is int or (type(value) is float and value.is_integer())


def compare(expected, row):
    for name, value in expected.items():
        if name == "rects":
            continue
        actual = row.get(name)
        if isinstance(value, list):
            valid = isinstance(actual, list) and all(
                all(map(integer, field)) if isinstance(field, list) else integer(field) for field in actual)
        else:
            valid = integer(actual)
        if not valid or actual != value:
            raise ValueError(f"expected {name} {value}")
    if not isinstance(row.get("rects"), list):
        raise ValueError("missing positioned paint")
    green, extra = set(), set()
    for rect in row["rects"]:
        if not isinstance(rect, list) or len(rect) != 7 or not all(map(integer, rect)):
            raise ValueError("invalid paint data")
        i, col, x, y, w, h, color = map(int, rect)
        if x < 0:
            raise ValueError("unexpected inline-start overflow")
        x += col * expected["size"][0]
        # The centered overlay is unfragmented: its white lower half
        # extends into the reference's white surround *below* the host.
        if not (0 <= col < row["columns"] and 0 <= i < len(expected["items"]) and
                0 <= x < x + w <= 100 and 0 <= y < y + h <= 200 and color in (0, 1, 2)):
            raise ValueError("unexpected paint outside panel")
        for px in range(x, x + w):
            for py in range(y, y + h):
                if py < 100:
                    (green.add if color == 1 else green.discard)((px, py))
                else:
                    (extra.discard if color == 2 else extra.add)((px, py))
    missing = 10000 - len(green) + len(extra)
    if not missing and row["rects"] != expected["rects"]:
        raise ValueError(f"expected ordered positioned paint {expected['rects']}")
    return missing
