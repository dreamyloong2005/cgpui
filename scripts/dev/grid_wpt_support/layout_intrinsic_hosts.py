"""Intrinsic sizing of bare, single-child blocks containing a normal Grid."""
from collections import Counter
import re

from . import boxes
from .box_lengths import linear_size
from .measurements import metrics

_KEYWORDS = {"min-content", "max-content", "fit-content"}
# A textless wrapper has no line boxes. Its inherited font data already
# travels with the descendant text; keep that data on the Grid and runs.
_FONT = {"font-family", "font-size", "line-height"}
_CONTAINER = _FONT | {"width", "height", "writing-mode"}
_CHILD = boxes.GRID | _FONT | {"width", "height", "selected", "float", "background-color", "color"}


def _percentage(value):
    return bool(re.fullmatch(r"\d+(?:\.\d+)?%", value) or ("%" in value and linear_size(value)))


def _logical_limits(grid):
    # GridTemplate owns logical intrinsic constraints. Keep numeric limits
    # in the usual Style channel; don't substitute a preferred size for a min.
    child = grid.copy()
    for axis in boxes.SIDES:
        logical = "inline-size" if axis == boxes.inline_axis(grid) else "block-size"
        for prefix in ("min-", "max-"):
            key = prefix + axis
            if child.get(key) in _KEYWORDS:
                child[prefix + logical] = child.pop(key)
    return child


def _float_host(parent, grid):
    # A shrink-to-fit wrapper containing a single auto-width Grid transfers
    # its inline constraint including the child's fixed outer decorations.
    if ("float" not in parent or parent.keys() - {"width", "height", "float"} or
            len(parent) != 2 or not _KEYWORDS.intersection(parent.values()) or
            "float" in grid or "writing-mode" in grid or
            any(grid.get(k, "max-content") not in _KEYWORDS for k in boxes.SIDES)):
        return None
    for key in grid.keys() - _CHILD:
        if re.fullmatch(r"border-(left|top|bottom|right)-(style|color)", key):
            continue
        if (not re.fullmatch(r"(margin|padding)-(left|top|bottom|right)|"
                             r"border-(left|top|bottom|right)-width", key) or
                not re.fullmatch(r"\d+(?:\.\d+)?px", grid[key])):
            return None
    child = dict(grid, display="inline-grid")
    if "width" in parent:
        child.setdefault("width", parent["width"])
    return child


def _padded_host(parent, grid):
    # A single min-content column sizes the wrapper from the child's
    # intrinsic contribution. Keep the cyclic padding live for the second
    # layout at that width: the child's final border box need not fit it.
    keys = {"display", "position", "box-sizing", "width", "height", "selected", "background-color",
            "max-width", "max-height", "grid-template-columns", "grid-template-rows"}
    # Chromium omits the zero border width but may retain the border style.
    keys.update("border-" + side + "-style" for sides in boxes.SIDES.values() for side in sides)
    edges = {"padding-" + side for sides in boxes.SIDES.values() for side in sides}
    if (parent != {"width": "min-content"} or grid.keys() - keys - edges or
            grid.get("box-sizing") != "border-box" or grid.get("position") != "relative" or
            not all(_percentage(grid.get(k, "")) for k in edges) or
            not all(re.fullmatch(r"repeat\(auto-fill, [1-9]\d*px\)", grid.get(k, ""))
                    for k in ("grid-template-columns", "grid-template-rows"))):
        return None
    child = grid.copy()
    for axis, logical in (("width", "inline-size"), ("height", "block-size")):
        cap = child.get("max-" + axis)
        if not re.fullmatch(r"[1-9]\d*px", cap or ""):
            return None
        if axis not in child:
            continue
        value = child.pop(axis)
        if value in ("min-content", "max-content"):
            child[logical] = value
            if axis == "width":
                child["justify-self"] = "start"
        elif re.fullmatch(r"[1-9]\d*px", value) and boxes.px(value) <= boxes.px(cap):
            # Preferred sizes on the native Style are content-box sizes;
            # equal outer limits encode an exact decorated border box.
            child["min-" + axis] = child["max-" + axis] = value
        else:
            return None
    return child


def intrinsic_hosts(nodes, styles):
    # Check the host and its immediate formatting context before transferring
    # any constraint. Never replace offsets or guess an intrinsic pixel size.
    computed = styles.copy()
    children = Counter(n["parent"] for n in nodes)
    for i, (node, grid) in enumerate(zip(nodes, styles, strict=True)):
        p = node["parent"]
        if not grid.get("selected") or grid.get("display") not in {"grid", "inline-grid"}:
            continue
        grid = computed[i] = _logical_limits(grid)
        if p < 0 or grid["display"] != "grid":
            continue
        host, parent = nodes[p], styles[p]
        if host["tag"] != "div" or children[p] != 1 or host["text"].strip():
            continue
        if host["parent"] < 0 and (child := _padded_host(parent, grid)):
            computed[p] = {**parent, "display": "grid", "grid-template-columns": "min-content",
                           "align-items": "start", "intrinsic_host": True}
            computed[i] = child
            continue
        if metrics(host):
            continue
        if host["parent"] < 0 and (child := _float_host(parent, grid)):
            computed[p], computed[i] = {}, child
            continue
        inline = boxes.inline_axis(parent)
        block = "height" if inline == "width" else "width"
        keyword = parent.get(inline)
        if (keyword not in _KEYWORDS or parent.keys() - _CONTAINER or grid.keys() - _CHILD or
                grid.get("writing-mode") != parent.get("writing-mode") or
                (block in parent and parent[block] not in _KEYWORDS)):
            continue
        outer = host["parent"]
        if outer >= 0 and (nodes[outer]["parent"] >= 0 or styles[outer].keys() - {"writing-mode"}):
            continue
        if keyword == "fit-content" and (outer >= 0 or inline != "width" or "float" in grid):
            continue
        child = grid.copy()
        if _percentage(child.get(block, "")):
            # The ordinary parent has auto block size. CSS Sizing §5.2.1
            # makes the entire cyclic block-size expression behave as auto.
            child.pop(block)
        if inline not in child or child[inline] == keyword:
            # With no decorations or other children the parent's intrinsic
            # inline size is precisely this Grid's corresponding contribution.
            child[inline] = keyword
            if keyword == "fit-content":
                child["display"] = "inline-grid"  # retain viewport available width
            computed[p] = {k: v for k, v in parent.items() if k == "writing-mode"}
        elif keyword == "fit-content" and _percentage(child[inline]):
            # A single auto track has the block's fit-content contribution.
            # Native layout first measures the nested Grid with an indefinite
            # inline size, then resolves its preferred size in the fitted area.
            computed[p] = {"display": "inline-grid", "width": keyword, "align-items": "start"}
        else:
            continue
        computed[i] = child
    return computed
