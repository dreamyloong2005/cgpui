"""Supplemental CSS Break Grid anchored descendants. Outside the css-grid gate."""
from math import gcd

import grid_break_wpt as common
from grid_wpt_support.break_descendant_compare import Case, compare
from grid_wpt_support.break_descendant_geometry import measure
from grid_wpt_support.break_panels import Boxes
from grid_wpt_support.break_tracks import pixels

PIN = {
    6: "e16952826bbfc7eb1a9d971b9b266766b078956e28976a987d696d3988079aaa",
    7: "ce76300cdf663c3b9352051977106136fe4e64a86e85daaaee5128b8d3372e41",
    12: "f827371d95b069d06c72e0f6bd3b0787fe047a997e0663e99c8b58023050df5c",
    13: "a318e96cbd4a71bcec1e1f58abb3f67cc967ffac8964b32be30ee59465405965",
    14: "dcef9026876cce0da1d305a06181bf764678f4975403c07e4da88a28040a84ba",
}
REFERENCE = "grid-item-oof-013-ref.html"
REFERENCE_SHA = "e927a9499091b04002ccc7fefcba861e918b99faaa01781588aeb368faa983ad"
COLORS = {"red": 0, "green": 1, "teal": 2, "orange": 3, "yellow": 4}


def rectangle(style, children):
    if (children or style.get("position") != "absolute" or style.get("background") not in COLORS or
            style.keys() - {"position", "left", "top", "width", "height", "background"}):
        raise ValueError("unexpected painted reference or backdrop")
    return [pixels(style.get("left", "0px")), pixels(style.get("top", "0px")),
            pixels(style["width"]), pixels(style["height"]), COLORS[style["background"]]]


def reference(source):
    boxes = Boxes(source)
    [[(panel, items)]] = boxes.stack
    if boxes.matches or panel != {"position": "relative", "width": "100px", "height": "100px"} or not items:
        raise ValueError("unexpected multicolor reference")
    return [rectangle(*item) for item in items]


def layer(style, children):
    allowed = {"position", "background", "inset", "grid-row", "grid-row-start"}
    if (children or style.keys() - allowed or style.get("position") != "absolute" or
            style.get("inset") != "0" or style.get("background") not in COLORS):
        raise ValueError("unexpected positioned descendant")
    if "grid-row" in style and "grid-row-start" not in style:
        first, last = (int(v) - 1 for v in style["grid-row"].split("/"))
    elif "grid-row-start" in style and "grid-row" not in style:
        first, last = int(style["grid-row-start"]) - 1, None
    else:
        raise ValueError("ambiguous positioned line")
    if first not in (1, 2) or (last is not None and not first < last <= 3):
        raise ValueError("unsupported positioned range")
    return first, last, COLORS[style["background"]]


def frame(source, multicolor=None):
    boxes = Boxes(source)
    [[(host, children)]] = boxes.stack
    *prefix, (grid, items) = children
    columns = int(host["columns"])
    width = pixels(host["width"])
    base = {"columns": str(columns), "height": "100px", "width": f"{width}px", "column-gap": "0",
            "column-fill": "auto"}
    if prefix:
        [under] = prefix
        backdrop = rectangle(*under)
    else:
        base["background"] = host.get("background")
        if base["background"] not in ("red", "yellow"):
            raise ValueError("unexpected host background")
        backdrop = [0, 0, width, 100, COLORS[base["background"]]]
    if (host != base or columns not in (2, 3) or width not in (100, 150) or
            grid.get("display") != "grid" or grid.get("position") != "relative" or
            grid.keys() - {"display", "position", "grid-template-rows", "row-gap"}):
        raise ValueError("unexpected host or containing Grid")
    if boxes.matches == ["./" + REFERENCE] and multicolor:
        ref = multicolor
    elif boxes.matches == ["../../reference/ref-filled-green-100px-square.xht"]:
        ref = [[0, 0, 100, 100, COLORS["green"]]]
    else:
        raise ValueError("missing or unexpected reftest reference")

    scale = columns // gcd(columns, width)
    gap = pixels(grid.get("row-gap", "0px")) * scale
    tracks = [None if t == "auto" else pixels(t) * scale for t in grid["grid-template-rows"].split()]
    (wrapper, leaves), *others = items
    empty = bool(leaves and leaves[-1] == ({}, []))
    if len(tracks) != 3 or wrapper != {"background": "green"} or len(leaves) != 2 + empty:
        raise ValueError("unexpected static block or tracks")
    layers = [layer(*leaf) for leaf in leaves[:2]]
    stack = []
    if others:
        [(style, blocks)] = others
        if style or not blocks:
            raise ValueError("unexpected second item")
        for css, nested in blocks:
            if nested or css.keys() != {"height", "break-inside"} or css["break-inside"] != "avoid":
                raise ValueError("unexpected block break")
            stack.append(pixels(css["height"]) * scale)
    expected = measure(width * scale // columns, 100 * scale, tracks, gap, stack, layers, empty)
    return Case(expected, width, backdrop, ref)


def panels(root, fixtures):
    common.check_reference(root)
    folder = "css/css-break/grid/"
    ref = reference(common.source(folder + REFERENCE, REFERENCE_SHA, root, fixtures)) if 13 in PIN else None
    return {n: frame(common.source(folder + f"grid-item-oof-{n:03}.html", sha, root, fixtures), ref)
            for n, sha in PIN.items()}


def native():
    return common.native("grid_descendant_break_wpt_test", "CGPUI_GRID_DESCENDANT_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
