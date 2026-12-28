"""An auto-sized Grid row supplies a percentage basis for nested scroll blocks."""
from . import boxes, glyph_paint, reference
from .layout_scroll_frames import SCROLL, CLASSIC
from .parsing_cases import case

NAME = "grid-child-percent-basis-resize-1.html"


def _request(nodes, styles, control):
    inner = 1 if control else 3
    if (len(nodes) <= inner+1 or [n["parent"] for n in nodes[:inner+1]] != list(range(-1, inner)) or
            any(n["tag"] != "div" for n in nodes) or any(n["text"].strip() for n in nodes[:inner+1]) or
            styles[inner] != SCROLL | {"height": "100%", "selected": True}):
        raise ValueError("expected a percentage scrollport")
    root = styles[0]
    children = []
    if control:
        if root.keys() != {"width", "height", "selected"}:
            raise ValueError("indefinite block reference")
    else:
        if (root.keys() != {"width", "display", "selected"} or root["display"] != "grid" or
                styles[1] != dict(selected=True) or
                styles[2].keys() != {"height", "max-height", "overflow-x", "overflow-y", "selected"} or
                styles[2]["height"] != "100%" or styles[2]["overflow-x"] != styles[2]["overflow-y"] or
                styles[2]["overflow-x"] != "hidden"):
            raise ValueError("expected a clipped percentage block in an unsized item")
        children.append(boxes.dimensions(styles[2]))
    children.append(dict(height_percent=100))
    for node, style in zip(nodes[inner+1:], styles[inner+1:], strict=True):
        text = node["text"]
        if node["parent"] != inner or style != dict(selected=True) or len(text) != 1 or text not in "0123456789":
            raise ValueError("unexpected scroll contents")
        children.append(glyph_paint.label(text, style))
    ctx = boxes.dimensions(root, True)
    ctx.update(bar_width=CLASSIC["gutter_width"], bar_height=CLASSIC["gutter_height"])
    return case(nodes[0]["line"], "reftest", boxes.template(root) if not control else "",
                "grid-scroll-basis", context=ctx, children=children)


def pair(nodes, styles, ref, other, name, wrappers):
    if wrappers != ([{}, {}], [{}, {}]):
        raise ValueError("unexpected scroll document context")
    return _request(nodes, styles, False) | dict(reference=name, reference_case=_request(ref, other, True))
