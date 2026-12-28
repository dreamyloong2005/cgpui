"""Validate native atlas uploads before clipping, including invisible cells."""
from . import visual_pixels


def _quad(tokens, clip):
    x, y, w, h, ink = visual_pixels._rect(tokens)
    if not all(v.is_integer() for v in (x, y, w, h)) or max(w, h) > 256:
        raise ValueError("invalid table text bounds")
    x, y, w, h = map(int, (x, y, w, h))
    mask = bytearray.fromhex(next(tokens, ""))
    if len(mask) != w*h or not any(mask):
        raise ValueError("missing table glyph coverage")
    if clip:
        left, top, width, height = clip
        # The renderer rejects zero-area clips before rounding the opposite
        # edge. The other axis can follow a fractional native line height.
        if width == 0 or height == 0:
            return ink, None
        if not all(v.is_integer() for v in clip):
            raise ValueError("unsupported fractional text clip")
        for i in range(len(mask)):
            if not (left <= x + i % w < left + width and top <= y + i // w < top + height):
                mask[i] = 0
    return ink, [x, y, w, h, *ink, mask.hex()] if any(mask) else None


def label(tokens, clip):
    encoded = next(tokens, "")
    text = bytes.fromhex(encoded).decode("ascii")
    count = int(next(tokens, ""))
    if not text or not 1 <= count <= 64:
        raise ValueError("invalid native table label")
    colors, quads = set(), []
    for _ in range(count):
        ink, quad = _quad(tokens, clip)
        colors.add(int.from_bytes(ink, "big"))
        if quad:
            quads.append(quad)
    color, = colors
    data = ["G", encoded, len(quads), *(field for q in quads for field in q)]
    return (text, color, clip), " ".join(map(str, data)) if quads else None
