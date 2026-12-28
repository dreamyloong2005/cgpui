"""Geometry-only minimum-size probes for horizontal and vertical grid lanes."""
import re

from . import boxes, diagram, reference
from .measurements import metrics
from .parsing_cases import case

FONT = {"font-size", "font-family", "line-height", "writing-mode"}
FRAME = {"width", "height"} | reference.BORDER
ROOT = FONT | FRAME | {"grid-template-columns", "grid-template-rows", "selected", "display",
                       "margin-top", "margin-bottom"}
DECORATION = {prop + "-" + edge for prop in ("padding", "margin") for edge in reference.SIDES}
ITEM = FONT | FRAME | DECORATION | {"background-color", "color"}
TRACK = r"(?:auto|\d+px|minmax\(auto, \d+px\))"


def matches(name):
    return bool(re.fullmatch(r"grid-lanes/items/(?:row|column)-minimum-size-grid-items-\d+\.html", name))


def vertical(style):
    if style.get("writing-mode") not in (None, "vertical-rl", "vertical-lr"):
        raise ValueError("unsupported lane writing mode")
    return "writing-mode" in style


def snapshot(nodes, styles, children, i, checks):
    root, style = nodes[i], styles[i]
    if (root["tag"] != "div" or root["parent"] != -1 or root["text"].strip() or metrics(root)
            or style.keys() - ROOT or style.get("display") != "grid-lanes" or len(children[i]) != 2):
        raise ValueError("expected an independent grid-lanes minimum size probe")
    axes = style.keys() & {"grid-template-columns", "grid-template-rows"}
    if not axes or any(not re.fullmatch(TRACK + r"(?: " + TRACK + r")?", style[key]) for key in axes):
        raise ValueError("unsupported minimum sizing track")
    rows = "grid-template-columns" not in axes
    # In vertical writing the inline axis is physical height. Keep the
    # original logical track list and writing mode for native placement.
    horizontal = rows == vertical(style)
    size = "width" if horizontal else "height"
    placement = "grid-row-start" if rows else "grid-column-start"
    context = boxes.root_box(style, {})
    if not {"width", "height"} <= context.keys() or any(key.endswith("_percent") for key in context):
        raise ValueError("expected two fixed container sizes")
    diagram.stroke(context, style, True)
    context.update(grid_profile=1, lane_rows=rows)
    leaves, assertions = [], []
    for j in children[i]:
        child, item = nodes[j], styles[j]
        if (child["tag"] != "div" or children[j] or item.keys() - ITEM - {placement} or
                item.get(placement) not in (None, "span 2") or
                any(boxes.px(item[k]) < 0 for k in item.keys() & DECORATION) or
                metrics(child).keys() != {"data-expected-" + size}):
            raise ValueError("unsupported lane minimum probe item")
        leaf = boxes.dimensions(item)
        if "width_percent" in leaf or "height_percent" in leaf:
            raise ValueError("percentage minimum probe item")
        if style.get("writing-mode") != item.get("writing-mode"):
            leaf["declarations"] += ";writing-mode:" + item.get("writing-mode", "horizontal-tb")
        text = child["text"].strip(reference.SPACE)
        if text:
            if (not re.fullmatch("[A-Z]{1,64}", text) or vertical(item) == horizontal or
                    ("height" if horizontal else "width") in item):
                raise ValueError("expected an unbreakable Ahem word along the grid axis")
            leaf.update(boxes.text_run(text, item))
        leaves.append(leaf)
        assertions.extend(checks(child, len(leaves), context))
    css = boxes.template(style)
    return case(root["line"], "geometry", css, context=context, children=leaves, checks=assertions)
