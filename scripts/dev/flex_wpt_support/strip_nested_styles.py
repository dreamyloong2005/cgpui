"""Physical edge and fill descriptions for independent strip trees."""
from .position_style import SIDES, edges, px


def appearance(node):
    style = node["style"]
    width, pattern, stroke = "0", "none", "black"
    if style.get("border", "0") != "0":
        width, pattern, stroke = style["border"].split()
    border = {}
    for side in SIDES:
        n = px(style.get("border-" + side + "-width", width))
        if n:
            border[side] = [n, style.get("border-style", pattern), style.get("border-color", stroke)]
    return style.get("background"), border


def walk(node):
    yield node
    for child in node["children"]:
        yield from walk(child)


def brushes(root):
    return [dict(paint=appearance(n)) for n in walk(root)]


def placed(nodes, frames):
    return [(rect, appearance(node)) for rect, node in zip(frames, nodes, strict=True)]


def spacers(layers, nested):
    # A single fixed rectangle on the reference may cover multiple adjacent
    # test descendants. Preserve the reference's own canvas and source order.
    for rect, paint in layers:
        yield rect, paint
        if paint[0] in nested:
            w, h, fill = nested[paint[0]]
            yield [*rect[:2], w, h], (fill, {})


def gutters(roots):
    styles = [host["style"] for host in roots]
    floated = styles[0].get("float") == "left"
    margins = []
    for s in styles:
        t, r, b, l = edges(s, "margin").values()
        if r or b or l or t < 0 or floated and t or s.get("float") != ("left" if floated else None):
            raise ValueError("unsupported gutter panel placement")
        margins.append(t)
    return dict(origin=[8, max(8, margins[0])], gaps=margins[1:] + [0], size=[800, 600], vertical=floated)
