"""Decode raw native shapes and complete atlas uploads before scissoring."""
from math import isfinite

from . import sizing_ink_rings, square_border, table_ink_glyphs
from .self_ink_stream import _rectangles


def _rect(tokens):
    frame = [float(next(tokens, "")) for _ in range(4)]
    if not all(isfinite(v) and abs(v) <= 4096 for v in frame) or min(frame[2:]) <= 0:
        raise ValueError("invalid sizing rectangle")
    return frame


def _rgb(tokens, transparent=False):
    ink = int(next(tokens, ""))
    if not (-1 if transparent else 0) <= ink <= 0xffffff:
        raise ValueError("invalid sizing rgb")
    return ink


class Plane:
    def __init__(self):
        self.commands = []
        self.words = []
        self.rings = []
        self.ahem = []

    def tiles(self, pieces, ahem=False):
        rects = list(pieces)
        if ahem:
            self.ahem.extend(rects)
        self.commands.extend(_rectangles(rects, 0, 0))

    def glyph(self, tokens, clip):
        (word, _, _), stream = table_ink_glyphs.label(tokens, clip)
        self.words.append(word)
        if stream:
            self.commands.append(stream)


def actual(raw):
    tokens = iter(raw.split())
    plane = Plane()
    n = int(next(tokens, ""))
    if not 1 <= n <= 64:
        raise ValueError("invalid sizing paint count")
    for _ in range(n):
        flag = next(tokens, "")
        if flag not in ("0", "1"):
            raise ValueError("invalid sizing clip")
        clip = _rect(tokens) if flag == "1" else None
        command = next(tokens, "")
        if command == "G":
            plane.glyph(tokens, clip)
            continue
        if command != "S":
            raise ValueError("invalid sizing paint")
        frame, tag = _rect(tokens), next(tokens, "")
        if tag == "O" and not clip:
            ring = dict(bounds=frame, radius=float(next(tokens, "")), width=float(next(tokens, "")), rgb=_rgb(tokens))
            plane.rings.append(ring)
            plane.tiles(sizing_ink_rings.native(ring))
        elif tag == "B":
            brush = float(next(tokens, "")), _rgb(tokens), _rgb(tokens, True)
            plane.tiles(square_border.clipped(frame, brush, clip))
        elif tag == "R":
            rgb = _rgb(tokens)
            plane.tiles(square_border.clipped(frame, rgb, clip), ahem=rgb == 0)
        else:
            raise ValueError("invalid sizing shape")
    if next(tokens, None) is not None:
        raise ValueError("extra sizing fields")
    return plane
