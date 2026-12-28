"""Intrinsic grid in a definite-width block, with one inline replaced descendant."""
import re

from . import boxes, diagram, reference
from .parsing_cases import case


def matches(nodes, styles, start):
    return (len(nodes) == len(styles) == start + 4 and
            [n["tag"] for n in nodes[start:]] == ["div", "div", "div", "canvas"] and
            styles[start+1].get("display") in ("grid", "inline-grid") and
            "width" in styles[start])


def request(nodes, styles, start, flush):
    if (not matches(nodes, styles, start) or
            [n["parent"] for n in nodes[start:]] != [-1, start, start+1, start+2] or
            any(n["text"].strip(reference.SPACE) for n in nodes[start:]) or
            any("image" in n for n in nodes[start:-1])):
        raise ValueError("expected a single nested canvas")
    parent, root, block, canvas = styles[start:]
    frame = {"selected", "display", "float", "height", "width", "grid-template-rows",
             "background-color"}
    if (parent.keys() - {"selected", "width"} or boxes.px(parent["width"]) <= 0 or
            root.keys() - frame or boxes.px(root.get("height", "")) <= 0 or
            boxes.px(root.get("grid-template-rows", "")) <= 0 or
            root.get("float") not in (None, "left") or
            root.get("width") not in (None, "min-content", "max-content", "fit-content")):
        raise ValueError("unsupported intrinsic Grid frame")
    fields = {"selected", "height", "display", "aspect-ratio", "overflow-x", "overflow-y"}
    asset = nodes[-1].get("image", {})
    if (block.keys() - {"selected", "height"} or canvas.keys() - fields or
            any(not re.fullmatch(r"\d+(?:\.\d+)?%", s.get("height", "")) for s in (block, canvas)) or
            canvas.get("display") != "inline" or not asset.get("image_canvas") or
            any(canvas.get("overflow-" + a, "clip") != "clip" for a in ("x", "y"))):
        raise ValueError("expected a transparent canvas with percentage height")

    # The parent contributes only the available inline size. A lone left
    # float uses the same shrink-to-fit sizing as an inline-grid here.
    context = boxes.root_box(root, parent)
    if "width" not in context:
        context["available_width"] = boxes.px(parent["width"])
    grid = dict(root)
    if grid.pop("float", None):
        grid["display"] = "inline-grid"
    diagram.decorate(nodes[start+1], grid, context, True)
    image = boxes.dimensions(canvas) | asset
    diagram.decorate(nodes[-1], canvas, image, False)
    child = boxes.dimensions(block) | dict(percent_host=True, children=[image])
    return case(nodes[start+1]["line"], "reftest", boxes.template(grid),
                context=context, children=[child])
