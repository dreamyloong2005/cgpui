"""Decode complete native panels. Translate both planes by one integer offset."""
from math import ceil
from . import self_ink_strokes, visual_pixels


def _rectangles(tiles, dx, dy):
    for x, y, w, h, rgb in tiles:
        yield " ".join(map(str, ["R", x+dx, y+dy, w, h, *rgb.to_bytes(3, "big")]))


def _glyph(tokens, dx, dy):
    name, count = next(tokens, ""), int(next(tokens, ""))
    if not 1 <= count <= 64:
        raise ValueError("invalid native glyph count")
    out = ["G", name, count]
    for _ in range(count):
        x, y, w, h, rgb = visual_pixels._rect(tokens)
        out.extend([x+dx, y+dy, w, h, *rgb, next(tokens, "")])
    return " ".join(map(str, out))


def actual(stream, items, dx, dy):
    tokens = iter(stream.split())
    n = int(next(tokens, ""))
    if not 1 <= n <= 128:
        raise ValueError("invalid original panel command count")
    styles = iter(self_ink_strokes.brushes(items))
    for _ in range(n):
        tag = next(tokens, "")
        if tag == "G":
            yield _glyph(tokens, dx, dy)
            continue
        brush = next(styles, None)
        if brush is None or brush[0] != tag:
            raise ValueError("wrong native panel brush")
        edge = float(next(tokens, "")) if tag == "B" else 0
        x, y, w, h, rgb = visual_pixels._rect(tokens)
        if int.from_bytes(rgb, "big") != brush[1] or tag == "B" and not 1 <= edge <= min(w, h)/2:
            raise ValueError("invalid box paint")
        tiles = self_ink_strokes.patterned([x, y, w, h], brush[1], brush[2], edge)
        yield from _rectangles(tiles, dx, dy)
    if next(styles, None) is not None or next(tokens, None) is not None:
        raise ValueError("missing or extra native brush")


def reference(items, frames, words, dx, dy):
    for cell in items:
        tiles = self_ink_strokes.control(cell, frames[cell.get("index", 0)])
        yield from _rectangles(tiles, dx, dy)
    for stream in words:
        tokens = iter(stream.split())
        if next(tokens, "") != "G":
            raise ValueError("invalid atlas word")
        yield _glyph(tokens, dx, dy)
        if next(tokens, None) is not None:
            raise ValueError("extra isolated word ink")


def image(view, commands):
    stream = list(commands)
    return visual_pixels.render(view, " ".join([str(len(stream)), *stream]), expanded_strokes=True)


def plane(frames):
    # A fixed additional em reserve includes visible unbreakable words in
    # narrower-than-text overflow cases. No clipping at a panel's origin.
    dx = 64 + ceil(-min(x for x, _, _, _ in frames))
    dy = 64 + ceil(-min(y for _, y, _, _ in frames))
    w = dx + 64 + ceil(max(x+w for x, _, w, _ in frames))
    h = dy + 64 + ceil(max(y+h for _, y, _, h in frames))
    return [0, 0, w, h], (dx, dy)
