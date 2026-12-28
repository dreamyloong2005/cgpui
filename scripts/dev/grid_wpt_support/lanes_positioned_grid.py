"""Shrink-wrapped lane container at a fixed block's padding corner.

Keep the underlay and the shared grid's rectangular overflow clip. Neither
the containing block nor the reference supplies used track/stacking sizes.
"""
import re

from . import boxes, lanes_diagram, reference


def matches(styles, first):
    return (first+1 < len(styles) and styles[first].get("position") == "relative"
            and styles[first+1].get("display") == "grid-lanes"
            and styles[first+1].get("position") == "absolute")


def request(nodes, styles, first, flush):
    outer, root = styles[first:first+2]
    k = first+1
    if (nodes[first]["parent"] != -1 or nodes[k]["parent"] != first or
            outer.keys() - {"position", "selected"} != {"width", "height", "background-color"} or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) or "image" in n for n in nodes[first:]) or
            any(not k <= n["parent"] < j for j, n in enumerate(nodes[k+1:], k+1)) or
            root.get("left") != "0px" or root.get("top") != "0px"):
        raise ValueError("unsupported positioned lane wrapper")
    w, h = (boxes.px(outer[key]) for key in ("width", "height"))
    layers = reference.frame(outer, 0, 0, w, h, [0]*4)
    if not layers or min(w, h) <= 0:
        raise ValueError("expected visible lane backdrop")
    # An absolute nonreplaced box with only left/top inset definite uses
    # shrink-to-fit width, exactly as an inline lane container here.
    axis = "rows" if "grid-template-rows" in root else "columns"
    key = "grid-template-" + axis
    fixed = "height" if axis == "rows" else "width"
    if (root.keys() - {"display", "selected", "position", "left", "top", "fit-tolerance", key, fixed}
            or not re.fullmatch(r"\d+px(?: (?:\d+px|auto))*", root.get(key, ""))
            or fixed in root and boxes.px(root[fixed]) <= 0
            or fixed not in root and "auto" in root[key]):
        raise ValueError("indefinite positioned lane tracks")
    css = [s.copy() for s in styles]
    for prop in ("position", "left", "top"):
        del css[k][prop]
    css[k]["display"] = "inline-grid-lanes"
    hidden = []
    slots = [j for j in range(k+1, len(nodes)) if nodes[j]["parent"] == k]
    for j in range(k+1, len(nodes)):
        s = css[j]
        if s.keys() & {"z-index", "position", "transform", "float"}:
            raise ValueError("positioned or reordered lane descendant")
        if not s.keys() & {"overflow-x", "overflow-y"}:
            continue
        if (j not in slots or s.get("display") != "grid" or s.get("overflow-x") != "hidden"
                or s.get("overflow-y") != "hidden" or any(p.startswith("border-") for p in s)):
            raise ValueError("expected borderless rectangular subgrid clip")
        del s["overflow-x"], s["overflow-y"]
        hidden.append(slots.index(j))
    row = lanes_diagram.request(nodes, css, k, flush, outer)
    if len(row["children"]) != len(slots):
        raise ValueError("unmapped positioned lane children")
    for index in hidden:
        row["children"][index].update(hidden=True, scrollable_x=True, scrollable_y=True)
    return row, layers
