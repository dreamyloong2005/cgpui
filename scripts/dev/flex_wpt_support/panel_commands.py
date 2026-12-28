"""Validate the native stream before interpreting CSS edge patterns."""
from math import isfinite


def commands(stream):
    tokens = iter(stream.split())
    count = int(next(tokens, ""))
    if not 1 <= count <= 128:
        raise ValueError("invalid native panel paint count")
    for _ in range(count):
        tag = next(tokens, None)
        if tag not in ("R", "B"):
            raise ValueError("expected opaque rectangles or square borders")
        edge = float(next(tokens, "")) if tag == "B" else 0
        if tag == "B" and edge <= 0:
            raise ValueError("empty border")
        x, y, w, h = (float(next(tokens, "")) for _ in range(4))
        if not all(isfinite(v) and abs(v) <= 4096 for v in (edge, x, y, w, h)) or min(w, h) <= 0:
            raise ValueError("invalid panel geometry")
        rgb = int.from_bytes(bytes(int(next(tokens, "")) for _ in range(3)), "big")
        yield edge, [x, y, w, h], rgb
    if next(tokens, None) is not None:
        raise ValueError("extra panel command data")
