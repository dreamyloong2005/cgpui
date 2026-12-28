"""Positioned block wrappers around independent, static Grid containers.

Only the outer, fixed-size block is handled here. Both the test and its
reference position their absolute child in native Grid layout, with an
explicit external containing block supplied in local coordinates.
"""
from . import boxes, diagram, protocol, reference

OUTER = reference.BORDER | {"selected", "background-color", "position", "width", "height",
                            "margin-bottom", "margin-left", "writing-mode"}
GRID = (reference.BORDER | boxes.GRID | {"selected", "background-color", "width", "height"}
        | {f"{edge}-{side}" for edge in ("margin", "padding") for side in reference.SIDES})
CHILD = (boxes.ITEM | set(reference.SIDES) |
         {"selected", "position", "width", "height", "background-color", "writing-mode"})


def matches(nodes, styles):
    return (len(nodes) >= 3 and len(nodes) == len(styles) and nodes[0]["parent"] == -1
            and styles[0].get("position") == "relative" and not styles[0].get("display")
            and styles[1].get("display") == "grid" and styles[2].get("position") == "absolute")


def _sizes(style):
    w, h = (reference.length(style.get(axis, "0px")) for axis in ("width", "height"))
    if min(w, h) <= 0:
        raise ValueError("expected a fixed-size positioned frame")
    return w, h


def _border(style):
    return [reference.length(style.get("border-" + edge + "-width", "0px"))
            for edge in reference.SIDES]


def _one(nodes, styles):
    outer, grid, child = styles
    mode = outer.get("writing-mode", "horizontal-tb")
    if (mode not in ("horizontal-tb", "vertical-rl") or outer.keys() - OUTER or
            outer.get("position") != "relative" or grid.keys() - GRID or
            grid.get("display") != "grid" or child.keys() - CHILD or
            child.get("position") != "absolute" or
            any(s.get("writing-mode", "horizontal-tb") != mode for s in styles)):
        raise ValueError("unsupported external containing block")
    w, h = _sizes(outer)
    gw, _ = _sizes(grid)
    _sizes(child)
    if not reference.color(child.get("background-color", "transparent")):
        raise ValueError("missing positioned child paint")
    t, r, b, l = _border(outer)
    # A border prevents margin collapse. The outer margin and its siblings
    # match on both sides, so the isolated pair can share a local origin.
    if min(t, r, b, l) <= 0:
        raise ValueError("uncertain containing-block edge")
    layers = reference.frame(outer, 64, 64, w+l+r, h+t+b, [t, r, b, l])
    _, gr, _, gl = _border(grid)
    gw += gl+gr+sum(reference.length(grid.get("padding-" + side, "0px"))
                    for side in ("left", "right"))
    left = reference.length(grid.get("margin-left", "0px"))
    top = reference.length(grid.get("margin-top", "0px"))
    if mode == "vertical-rl":
        left = w - gw - reference.length(grid.get("margin-right", "0px"))
    local = [dict(nodes[1], parent=-1), dict(nodes[2], parent=0)]
    style = {k: v for k, v in grid.items() if not k.startswith("margin-")}
    cb = dict(cb_x=-left, cb_y=-top, cb_width=w, cb_height=h)
    result = diagram.request(local, [style, child], 0, containing=cb)
    result["context"].update(shift_x=64+l+left, shift_y=64+t+top)
    result["backdrop"] = layers
    return result


def requests(test, styles, ref, ref_styles, name):
    if not (len(test) == len(ref) == len(styles) == len(ref_styles) and len(test) % 3 == 0):
        raise ValueError("unequal external containing block trees")
    for nodes in (test, ref):
        for i, node in enumerate(nodes):
            parent = i-1 if i % 3 else -1
            if (node["parent"] != parent or node["tag"] != "div" or
                    node["text"].strip(reference.SPACE) or "image" in node):
                raise ValueError("unsupported containing block contents")
    results = []
    for i in range(0, len(test), 3):
        if styles[i] != ref_styles[i]:
            raise ValueError("different positioned wrappers")
        a = _one(test[i:i+3], styles[i:i+3])
        b = _one(ref[i:i+3], ref_styles[i:i+3])
        if protocol.request(0, a) == protocol.request(0, b):
            raise ValueError("indistinguishable external containing block requests")
        a.update(reference=name, positioned_tile=len(results), reference_case=b)
        results.append(a)
    return results
