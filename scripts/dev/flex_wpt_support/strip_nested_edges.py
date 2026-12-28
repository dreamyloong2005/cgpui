"""Map physical PaintList strokes and side rectangles to authored dash styles."""
from .panel_colors import color
from .panel_commands import commands
from .panel_surface import sides, tile
from .position_style import SIDES


def _edge(rect, side, style, rgb):
    if style == "solid":
        yield from tile(rect, rgb)
        return
    if style not in ("dotted", "dashed"):
        raise ValueError("unknown strip edge style")
    # Like panel_surface.sides, dash spacing is one shared CSS adapter
    # policy. Use each physical side's own native width and extent.
    x, y, w, h = rect
    horizontal = side in ("top", "bottom")
    length, thick = (w, h) if horizontal else (h, w)
    if min(thick, length) <= 0:
        raise ValueError("invalid strip edge")
    unit = thick if style == "dotted" else 3*thick
    n = max(1, round((length / unit - 1)/2))
    if n > 2048:
        raise ValueError("too many strip decorations")
    for i in range(0, 2*n+1, 2):
        a = round(i * length / (2*n+1))
        d = round((i+1) * length / (2*n+1)) - a
        yield from tile([x+a, y, d, h] if horizontal else [x, y+a, w, d], rgb)


def _uniform(edges):
    return len(edges) == 4 and len({tuple(v) for v in edges.values()}) == 1


def target(layers):
    for rect, (fill, edges) in layers:
        if fill is not None:
            yield from tile(rect, color(fill))
        if not edges:
            continue
        if _uniform(edges):
            n, pattern, stroke = edges["top"]
            yield from sides(rect, [n]*4, color(stroke), pattern)
            continue
        x, y, w, h = rect
        t, r, b, l = (edges[k][0] if k in edges else 0 for k in SIDES)
        parts = ([x, y, w, t], [x+w-r, y+t, r, h-t-b], [x, y+h-b, w, b], [x, y+t, l, h-t-b])
        for side, part in zip(SIDES, parts, strict=True):
            if side in edges:
                _, pattern, stroke = edges[side]
                yield from _edge(part, side, pattern, color(stroke))


def _roles(items, frames):
    for item, (_, _, w, h) in zip(items, frames, strict=True):
        fill, edges = item["paint"]
        if fill is not None and w and h:
            yield "fill", None
        if _uniform(edges):
            yield "stroke", edges["top"][1]
        else:
            for side in SIDES:
                if side in edges:
                    yield side, edges[side][1]
        for _ in range(item.get("runs", len(item.get("cells", [])))):
            yield "fill", None


def subject(stream, items, frames):
    for (role, pattern), (stroke, rect, rgb) in zip(_roles(items, frames), commands(stream), strict=True):
        if bool(stroke) != (role == "stroke"):
            raise ValueError("wrong nested stroke kind")
        if stroke:
            yield from sides(rect, [stroke]*4, rgb, pattern)
        elif role == "fill":
            yield from tile(rect, rgb)
        else:
            yield from _edge(rect, role, pattern, rgb)
