"""Exact testharness comparisons, distinct from checkLayout pixel tolerances."""
from copy import deepcopy
import math
from operator import add, eq, gt, le, lt, ne, sub
from struct import pack, unpack

from .geometry_boxes import FLEX, native_box


def relations(name, source, styles, body, tree):
    nodes = source["nodes"]
    boxes, counts, ids = [], [], {}
    end = 0
    for root, style in enumerate(styles):
        if root >= end and nodes[root]["tag"] == "input" and style.get("display") == "inline-block":
            ids[nodes[root]["attrs"]["id"]] = [len(boxes), 0]
            boxes.append(native_box(nodes[root], style, {}, False))
            counts.append(1)
            continue
        if root < end or style.get("display") not in FLEX and not nodes[root].get("block_host"):
            continue
        end = root + 1
        while end < len(nodes) and nodes[end]["parent"] >= root:
            end += 1
        for i in range(root, end):
            ids[nodes[i]["dom_index"]] = [len(boxes), i - root]
            if key := nodes[i]["attrs"].get("id"):
                ids[key] = [len(boxes), i - root]
        boxes.append(tree(nodes, styles, root, end, body))
        counts.append(end - root)

    def reference(expr):
        if isinstance(expr, int):
            return expr
        if len(expr) == 3:
            return [expr[0], reference(expr[1]), reference(expr[2])]
        return dict(box=ids[expr[0]][0], index=ids[expr[0]][1], metric=expr[1])

    checks = [dict(op=op, left=reference(a), right=reference(b)) for op, a, b in source["comparisons"]]
    if not boxes:
        raise ValueError("no native flex subject")
    case = dict(kind="geometry", name=name, boxes=boxes, counts=counts,
                exact=True, expected=checks)
    if not (sweep := source["sweep"]):
        return [case]
    if len(boxes) != 1 or ids["flex"] != [0, 0] or sweep["axis"] not in boxes[0]:
        raise ValueError("unsupported rounding sweep topology")
    rows = []
    for size in sweep["values"]:
        previous = boxes
        boxes = deepcopy(previous)
        boxes[0][sweep["axis"]] = size
        rows.append(dict(case, name=f"{name} {size}px", before=previous, boxes=boxes))
    return rows


def _pixel(v):
    # Round-trip the public native float before evaluating a CSS border edge.
    return unpack("f", pack("f", v))[0]


def exact(case, frames):
    def value(expr):
        if isinstance(expr, int):
            return expr
        if isinstance(expr, list):
            op, a, b = expr
            return {"+": add, "-": sub, "max": max}[op](value(a), value(b))
        x, y, width, height = map(_pixel, frames[expr["box"]][expr["index"]])
        return {"offsetHeight": math.floor(height + .5), "width": width, "height": height,
                "offsetWidth": math.floor(width + .5), "x": x, "y": y,
                "offsetTop": math.floor(y + .5), "offsetLeft": math.floor(x + .5),
                "right": _pixel(x + width), "bottom": _pixel(y + height), "top": y, "left": x}[expr["metric"]]

    mismatches, actual = [], []
    for check in case["expected"]:
        pair = [value(check["left"]), value(check["right"])]
        test = {"assert_equals": eq, "lt": lt, "le": le, "assert_greater_than": gt,
                "assert_less_than": lt, "assert_less_than_equal": le, "assert_not_equals": ne}[check["op"]]
        if not test(*pair):
            mismatches.append({**check, "actual": pair})
        actual.append(pair)
    return dict(status="failed" if mismatches else "passed", actual=actual, mismatches=mismatches)
