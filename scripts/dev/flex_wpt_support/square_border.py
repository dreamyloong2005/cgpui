"""Check solid/combined drawing counts; rasterize solely from observed strokes."""
from collections import Counter


def palette(ink, asset):
    colors = Counter()
    for item in ink:
        colors.update(item.get("glyphs", []))
        fill = asset["background"] if item.get("bitmap") else item["fill"]
        edges = [(w, rgb) for w, rgb in item.get("edges", {}).values() if rgb is not None and w > 0]
        if len(edges) == 4 and len(set(edges)) == 1:
            width, color = edges[0]
            colors[(width, color, -1 if fill is None else fill)] += 1
        else:
            if fill is not None:
                colors[fill] += 1
            colors.update(rgb for _, rgb in edges)
    return colors


def pieces(rect, brush):
    if isinstance(brush, int):
        yield [*rect, brush]
        return
    width, rgb, fill = brush
    x, y, w, h = rect
    if not 0 < 2*width <= min(w, h):
        raise ValueError("invalid rectangular stroke")
    if fill != -1:
        yield [x, y, w, h, fill]
    yield [x, y, w, width, rgb]
    yield [x, y+h-width, w, width, rgb]
    yield [x, y+width, width, h-2*width, rgb]
    yield [x+w-width, y+width, width, h-2*width, rgb]


def clipped(rect, brush, clip):
    for x, y, w, h, rgb in pieces(rect, brush):
        if clip:
            left, top, cw, ch = clip
            end_x, end_y = min(x+w, left+cw), min(y+h, top+ch)
            x, y = max(x, left), max(y, top)
            w, h = max(0, end_x-x), max(0, end_y-y)
        if w and h:
            yield [x, y, w, h, rgb]
