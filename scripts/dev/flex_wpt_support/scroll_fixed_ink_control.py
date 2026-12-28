"""Compose in-flow reference surfaces; the scrollport clips descendants only."""
from .panel_surface import sides, tile
from .position_style import SIDES
from .scroll_fixed_ink_source import brush


def plan(root, count, gutter):
    def visit(node, depth=0):
        paint = brush(node)
        # The table wrapper and row are unpainted. Their cells supply
        # the same slots as the inline-block control on the preceding row.
        if node["tag"] in ("table", "tr"):
            if paint["edges"] or paint["clip"] or paint["fill"] is not None:
                raise ValueError("decorated scroll-control table")
        else:
            yield dict(paint, depth=depth)
            depth += 1
        for child in node["children"]:
            yield from visit(child, depth)
    items = list(visit(root))
    slots = list(range(count))
    if count == 3 and len(items) == 2:
        # A definite reference block replaces the outer container and
        # its equally sized flex item. The inner percentage child remains.
        slots = [0, 2]
    if len(items) != len(slots):
        raise ValueError("unrecognized scroll-control structure")
    return dict(items=items, slots=slots, gutter=gutter)


def _crop(draw, clip):
    x, y, w, h, rgb = draw
    left, top, right, bottom = clip
    x0, y0 = max(x, left), max(y, top)
    if min(x+w, right) > x0 and min(y+h, bottom) > y0:
        yield [x0, y0, min(x+w, right)-x0, min(y+h, bottom)-y0, rgb]


def compose(control, frames):
    stack = [None]
    for index, item in zip(control["slots"], control["items"], strict=True):
        del stack[item["depth"]+1:]
        clip = stack[-1]
        box = frames[index]
        widths = [item["edges"].get(k, [0])[0] for k in SIDES]
        draws = list(tile(box, item["fill"])) if item["fill"] is not None else []
        if any(widths):
            draws.extend(sides(box, widths, item["edges"]["top"][1]))
        for d in draws:
            if clip is None:
                yield d
            else:
                yield from _crop(d, clip)
        if item["clip"]:
            x, y, w, h = box
            t, r, b, l = widths
            bar = control["gutter"] if item["forced"] else 0
            port = x+l, y+t, x+w-r-bar, y+h-b-bar
            clip = port if not clip else tuple(f(a, b) for f, a, b in zip((max, max, min, min), port, clip))
        stack.append(clip)
