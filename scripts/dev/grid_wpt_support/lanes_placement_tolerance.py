"""Percentage tie thresholds: independent, non-wrapping floated pairs."""
import re

from . import boxes, diagram, lanes_diagram, lanes_placement_stacks

PATH = re.compile(r"grid-lanes/item-placement/fit-tolerance/fit-tolerance-percentage-(?:intrinsic-)?row-002\.html")
GRID = {"width", "height", "min-height", "max-height", "display", "selected",
        "background-color", "grid-template-rows", "fit-tolerance", "aspect-ratio"}


def _unwrap(nodes, styles, lane):
    root = styles[0]
    if root.pop("float", "") != "left":
        raise ValueError("expected a left float")
    if len(nodes) < 4:
        raise ValueError("missing threshold panel children")
    if root.keys() == {"height", "selected"}:
        # The final float is the only child of a definite-height float.
        if styles[1].pop("float", "") != "left":
            raise ValueError("expected a nested float")
        styles[1] = boxes.root_limits(styles[1], root)
    elif lane and root.get("display") in ("grid", "flex"):
        # One default-stretch child. In both cases the width/height are
        # definite *external* constraints, not lane layout results.
        child = styles[1]
        if child.keys() & {"height", "min-height", "max-height", "aspect-ratio"}:
            raise ValueError("non-stretchable lane child")
        if root["display"] == "grid":
            if (root.keys() != {"display", "selected", "margin-right", "grid-template-columns", "grid-template-rows"}
                    or "width" in child):
                raise ValueError("unsupported external grid")
            child.update(width=root["grid-template-columns"], height=root["grid-template-rows"])
        elif root.keys() == {"display", "height", "selected", "margin-right"} and "width" in child:
            child.update(height=root["height"])
        else:
            raise ValueError("unsupported external flexbox")
        child["margin-right"] = root["margin-right"]
    else:
        # Percent block constraints against the indefinite body compute
        # as auto/none here, unlike those with a definite parent above.
        for key in ("height", "max-height"):
            if root.get(key, "").endswith("%"):
                del root[key]
        return nodes, styles
    if len(nodes) < 3 or nodes[1]["parent"] != 0 or any(n["parent"] < 1 for n in nodes[2:]):
        raise ValueError("unexpected float sibling")
    return [dict(n, parent=n["parent"]-1) for n in nodes[1:]], styles[1:]


def _panels(nodes, styles, lane):
    roots = [i for i, n in enumerate(nodes) if n["parent"] == -1]
    total = 0
    if len(roots) not in (5, 6) or any(n["tag"] != "div" or n["text"].strip() or "image" in n for n in nodes):
        raise ValueError("unexpected percentage gallery")
    for start, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        tree = [nodes[start]] + [dict(n, parent=n["parent"]-start) for n in nodes[start+1:end]]
        tree, css = _unwrap(tree, [dict(s) for s in styles[start:end]], lane)
        root = css[0]
        if (root.pop("margin-right", "") != "10px" or root.keys() - GRID or
                root.get("grid-template-rows") != "repeat(2, 100px)" or
                root.get("display") != ("grid-lanes" if lane else "grid") or "background-color" not in root):
            raise ValueError("unexpected percentage lane panel")
        leaves = [s for s in css[1:] if "display" not in s]
        if (len(leaves) != 3 or any(s.keys() != {"width", "background-color", "selected"} for s in leaves)
                or not lane and [s for s in css[1:] if "display" in s] != [{"display": "flex", "selected": True}]*2):
            raise ValueError("expected three empty colored items")
        bound = sum(boxes.px(s["width"]) for s in leaves)
        # Fixed stacking sizes cannot consume more than their sum. Boxes
        # all fit on one line, so neither rounding nor wrapping can affect
        # the order. Background plus every overflow rectangle is compared.
        if "width" in root and boxes.px(root["width"]) < bound:
            raise ValueError("insufficient space for reference row")
        total += (boxes.px(root["width"]) if "width" in root else bound) + 10
        if total > 784:
            raise ValueError("percentage panels may wrap")
        ratio = root.pop("aspect-ratio", None)
        root.setdefault("width", "max-content")
        if lane:
            row = lanes_diagram.request(tree, css, 0, False)
            if ratio:
                if root["width"] == "max-content" or root.keys() & {"height", "min-height", "max-height"}:
                    raise ValueError("unexpected ratio constraints")
                row.update(property="lane-tolerance-ratio", to="aspect-ratio:" + ratio)
        else:
            if ratio:
                raise ValueError("unexpected reference ratio")
            lanes_placement_stacks.lower(tree, css, 0)
            row = diagram.request(tree, css, 0)
        yield row


def requests(nodes, styles, ref, css, name):
    pairs = zip(_panels(nodes, styles, True), _panels(ref, css, False), strict=True)
    return [a | dict(reference_case=b, reference=name, panel_index=i) for i, (a, b) in enumerate(pairs)]
