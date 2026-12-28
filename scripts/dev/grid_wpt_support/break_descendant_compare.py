"""Composite real paint and background continuations against a pinned independent reference."""
from typing import NamedTuple


class Case(NamedTuple):
    expected: dict
    host_width: int
    backdrop: list[int]
    reference: list[list[int]]


def integer(n):
    return type(n) is int or (type(n) is float and n.is_integer())


def compare(case, row):
    expected, host_width, backdrop, reference = case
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

    width, page = expected["size"][0], expected["page"]
    scale = page // 100
    # 014 has a wider multicolumn host than the red square behind it.
    # Check the transparent space to the right as well.
    stride = max(page, width * expected["columns"], host_width * scale)
    canvas = bytearray([255]) * (stride * page)

    def paint(target, x, y, w, h, color):
        if not (0 <= x < x + w <= stride and 0 <= y < y + h <= page and 0 <= color <= 4):
            raise ValueError("unexpected paint outside panel")
        for line in range(y, y + h):
            start = line * stride + x
            target[start:start + w] = bytes([color]) * w

    wanted = canvas.copy()
    for target, areas in ((canvas, [backdrop]), (wanted, reference)):
        for x, y, w, h, c in areas:
            paint(target, x * scale, y * scale, w * scale, h * scale, c)
    if not isinstance(row.get("rects"), list):
        raise ValueError("missing Grid descendant paint")
    commands = []
    for rect in row["rects"]:
        if not isinstance(rect, list) or len(rect) != 7 or not all(map(integer, rect)):
            raise ValueError("invalid paint data")
        i, col, x, y, w, h, color = map(int, rect)
        if not (0 <= i < len(row["clips"]) and 0 <= col < row["columns"] and 0 <= x < x + w <= width):
            raise ValueError("invalid clip owner, column or width")
        if commands and i < commands[-1][0]:
            raise ValueError("unexpected slice paint order")
        commands.append((i, col, x, y, w, h, color))
    for i, clip in enumerate(row["clips"]):
        for owner, col, x, y, w, h, color in commands:
            if owner == i:
                paint(canvas, col * width + x, y, w, h, color)
        for owner, col, y, h, color in row["fills"]:
            if owner == i and color >= 0:
                paint(canvas, int(col * width + clip[2]), int(y), int(clip[4]), int(h), int(color))
    # Count a differing CSS pixel once even if several thirds differ.
    differing = {(i % stride // scale, i // stride // scale)
                 for i, (a, b) in enumerate(zip(canvas, wanted)) if a != b}
    if not differing and row["rects"] != expected["rects"]:
        raise ValueError(f"expected ordered descendant paint {expected['rects']}")
    return len(differing)
