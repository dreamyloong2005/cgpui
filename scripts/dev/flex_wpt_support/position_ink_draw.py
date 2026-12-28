"""Decode native opaque rectangle streams and independent fixed-panel styles."""
from math import isfinite

from .panel_surface import sides, tile
from .position_style import SIDES


def _pattern(borders):
    kinds = {kind for _, kind, _ in borders.values()}
    if len(kinds) != 1 or not kinds <= {"solid", "dotted"}:
        raise ValueError("unknown positioned stroke pattern")
    return next(iter(kinds))


def _patterns(styles):
    for style in styles:
        edges = style["borders"]
        if len(edges) == 4 and len({n for n, _, _ in edges.values()}) == 1:
            yield _pattern(edges)


def native(stream, styles, origin=(0, 0), underlay=0):
    tokens = iter(stream.split())
    patterns = _patterns(styles)
    count = int(next(tokens, ""))
    if not underlay < count <= 128:
        raise ValueError("invalid number of positioned drawings")
    for index in range(count):
        x, y, w, h = (float(next(tokens, "")) for _ in range(4))
        fill, size = int(next(tokens, "")), float(next(tokens, ""))
        edge, opacity = int(next(tokens, "")), float(next(tokens, ""))
        if (not all(isfinite(v) and abs(v) <= 4096 for v in (x, y, w, h, size))
                or min(w, h, size) < 0 or not 0 < opacity <= 1 or (edge < 0) != (size == 0)
                or min(fill, edge) < -1 or not 0 <= max(fill, edge) <= 0xffffff
                or (opacity != 1 and fill < 0)):
            raise ValueError("malformed positioned drawing")
        dx, dy = (0, 0) if index < underlay else origin
        rect = [dx+x, dy+y, w, h]
        ink = list(tile(rect, fill)) if fill >= 0 else []
        if edge >= 0:
            ink.extend(sides(rect, [size]*4, edge, next(patterns, "")))
        yield ink, opacity
    if next(tokens, None) is not None or next(patterns, None) is not None:
        raise ValueError("extra data or missing positioned stroke")


def control(frames, colors):
    for rect, style in zip(frames, colors, strict=True):
        fill, borders = style["fill"], style["borders"]
        ink = list(tile(rect, fill)) if fill is not None else []
        if borders:
            stroke, = {color for _, _, color in borders.values()}
            widths = [borders[side][0] for side in SIDES]
            ink.extend(sides(rect, widths, stroke, _pattern(borders)))
        yield ink, style.get("opacity", 1)
