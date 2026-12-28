"""Out-of-flow descendants of a relatively positioned Grid item.

The all-auto insets in this host leave each leaf at its hypothetical
origin. Retain empty static wrappers, source order and actual CSS sizes.
"""
import re

from . import boxes, reference

ITEM = {"selected", "display", "position", "background-color", "grid-column-start",
        "grid-column-end", "grid-row-start", "grid-row-end"}
LEAF = {"selected", "display", "position", "width", "height", "background-color"}


def _leaf(style):
    if (style.keys() - LEAF or style.get("display", "block") != "block" or
            not reference.color(style.get("background-color", "transparent"))):
        raise ValueError("unsupported positioned leaf style")
    for axis in ("width", "height"):
        value = style.get(axis, "")
        if not re.fullmatch(r"\d+(?:\.\d+)?(?:px|%)", value):
            raise ValueError("unsupported positioned leaf size")
    size = boxes.dimensions({k: style[k] for k in ("width", "height")})
    if style["position"] == "fixed":
        return dict(size, fixed=True, viewport_cb=True)
    return dict(size, absolute=True)


def request(layout, index, indices):
    node, style = layout.nodes[index], layout.styles[index]
    if (style.get("position") != "relative" or style.get("display", "block") != "block" or
            not layout.children[index]):
        return None
    # Do not intercept ordinary in-flow paint or paths through nested grids.
    line = target = layout.children[index]
    for _ in range(8):
        if any(layout.styles[i].get("position") in ("absolute", "fixed") for i in target):
            break
        if len(target) != 1 or layout.styles[target[0]].get("display", "block") not in ("block", "inline"):
            return None
        target = layout.children[target[0]]
    else:
        return None
    parent = node["parent"]
    grid = layout.styles[parent]
    if (layout.nodes[parent]["parent"] != -1 or grid.get("display") != "grid" or
            grid.keys() & {"direction", "writing-mode", "transform", "filter", "contain"} or
            style.keys() - ITEM or node["tag"] != "div" or node["text"].strip(reference.SPACE)):
        raise ValueError("unsupported relative Grid containing block")
    indices.append(index)

    def build(n, depth):
        indices.append(n)
        child, css = layout.nodes[n], layout.styles[n]
        children = layout.children[n]
        if (depth > 8 or child["tag"] not in ("div", "span") or "image" in child or
                child["text"].strip(reference.SPACE)):
            raise ValueError("expected inert positioning wrapper or empty positioned leaf")
        if css.get("position") in ("absolute", "fixed"):
            if children:
                raise ValueError("positioned leaf cannot host descendants")
            return _leaf(css)
        inline = child["tag"] == "span"
        if (len(children) != 1 or css.keys() - {"display", "selected"} or
                css.get("display", "block") != ("inline" if inline else "block")):
            raise ValueError("nonempty or decorated static positioning wrapper")
        return dict(item_position_host=True, static_wrapper=True, inline_wrapper=inline,
                    children=[build(children[0], depth+1)])

    if len(line) > 16 or (len(line) > 1 and any("position" not in layout.styles[n] for n in line)):
        raise ValueError("mixed positioning host content")
    return dict(boxes.dimensions(style), item_position_host=True, children=[build(n, 1) for n in line])
