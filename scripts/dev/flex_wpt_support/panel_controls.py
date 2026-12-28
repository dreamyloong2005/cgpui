"""Render the independently measured inline controls and fixed-width Ahem cells."""
from .panel_colors import color
from .panel_surface import origins, sides, tile
from .position_style import SIDES


def _matrix(surface, origin, panel, words):
    dx, dy = origin
    outer, child = panel
    x, y, w, h = child
    x, y = x + dx, y + dy
    yield from tile([dx, dy, *outer[2:]], surface["background"])
    yield from sides([x, y, w, h], [surface["stroke"]] * 4, surface["border"])
    inset, em = surface["inset"], surface["em"]
    x += inset
    y += inset
    # An unbreakable X overflows a narrower box. Only the space can wrap.
    yield from tile([x, y, em, em], surface["ink"])
    if words == 2:
        start = (x + 2*em, y) if w - 2*inset >= 3*em else (x, y + em)
        yield from tile([*start, em, em], surface["ink"])


def compose(case):
    frames = case["expected"]
    for i, (origin, panel) in enumerate(zip(origins(case, frames), frames, strict=True)):
        yield from _matrix(case["surface"], origin, panel, case["surface"]["words"][i])


def strip(layers):
    for rect, (fill, edges) in layers:
        if fill is not None:
            yield from tile(rect, color(fill))
        if edges:
            _, style, stroke = edges["top"]
            if any(e[1:] != [style, stroke] for e in edges.values()):
                raise ValueError("unexpected strip border")
            yield from sides(rect, [edges[k][0] for k in SIDES], color(stroke), style)
