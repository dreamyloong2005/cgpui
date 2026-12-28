"""Encode source CSS brushes and unpositioned word metrics."""
import re

from .panel_colors import color
from .self_ink_source import _nodes, _word


def brush(node):
    css = node["style"]
    fill = css.get("background")
    if css.get("border") not in (None, "1px solid black") or css.get("color", "black") != "black":
        raise ValueError("unsupported classic decoration")
    rgb = int(fill[1:], 16) if fill and re.fullmatch("#[0-9a-f]{6}", fill) else color(fill)
    return dict(fill=rgb, edge=0 if "border" in css else -1)


def describe(node):
    item = brush(node)
    css = node["style"]
    text = node.get("text") if css.get("visibility") != "collapse" else None
    anonymous = css.get("display") in ("flex", "inline-flex")
    if text and not anonymous:
        item.update(text=text, clip=css.get("overflow") in ("hidden", "clip"))
    yield item
    if text and anonymous:
        # Anonymous text child; its parent's decoration must not repeat.
        yield dict(fill=-1, edge=-1, text=text)
    for child in node["children"]:
        yield from describe(child)


def requests(case, request):
    tree, *measurements = case["boxes"]
    items, = case["surface"]["classic"]
    fields, masks = [], []
    for node, item in zip(_nodes(tree), items, strict=True):
        fields.extend([item["fill"], item["edge"]])
        for word in item.get("text", "").split():
            masks.append(_word(node, word, request))
    if not all(b.get("measure_text") for b in measurements):
        raise ValueError("invalid intrinsic classic probe")
    panel = "panel classic " + request(tree).removeprefix("layout ") + " " + " ".join(map(str, fields))
    return [panel, *map(request, measurements), *masks]
