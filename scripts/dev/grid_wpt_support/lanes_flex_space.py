"""Prove a single-line Flex -> Grid reference cannot require flex shrink."""
import re

from . import boxes


def fixed_area(parent, line, axis):
    # Only a lower bound is needed. Fixed tracks inside a mixed list
    # cannot shrink below their pixel size, even if the grid overflows.
    value = parent.get("grid-template-" + axis + "s", "")
    start = line.get("grid-" + axis + "-start")
    end = line.get("grid-" + axis + "-end")
    if not value:
        return None
    repeat = re.fullmatch(r"repeat\((\d+), *(\d+(?:\.\d+)?px)\)", value)
    if repeat:
        if (start is None or not start.isdecimal() or not 1 <= int(start) <= int(repeat[1])
                or end is not None):
            return None
        return boxes.px(repeat[2])
    tracks = value.split()
    if not all(re.fullmatch(r"\d+(?:\.\d+)?(?:px|fr)|auto|max-content", t) for t in tracks):
        return None
    if start is None and end is None and len(tracks) == 1:
        start = "1"
    if start is None or not start.isdecimal() or not 1 <= int(start) <= len(tracks):
        return None
    offset = int(start)-1
    if end is None:
        span = 1
    elif m := re.fullmatch(r"span ([1-9]\d*)", end):
        span = int(m[1])
    elif end.isdecimal():
        span = int(end) - int(start)
    else:
        return None
    if span < 1 or offset + span > len(tracks):
        return None
    part = tracks[offset:offset+span]
    if part == ["max-content"]:
        return float("inf")
    fixed = sum(boxes.px(t) for t in part if t.endswith("px"))
    return fixed + (span-1)*boxes.px(parent.get(axis + "-gap", "0px"))


def single_axis(parent, lines, flush):
    # N automatically placed lines in N rows (or columns) share
    # one implicit auto track. Only this simple stretch case can rely on
    # the parent content size as a lower bound for each line.
    if (parent.get("display") != "grid" or
            parent.get("grid-auto-flow", "row") not in ("row", "dense", "row dense", "column") or
            parent.keys() & {"grid-auto-rows", "grid-auto-columns", "grid-template-areas",
                             "align-content", "justify-content", "float"} or
            any(line.get("display", "block") not in ("block", "flex") or
                line.keys() & (boxes.ITEM | {"position"}) or
                line.get("display") == "flex" and line.keys() & {"width", "height"}
                for line in lines)):
        return None
    for axis, other in (("column", "row"), ("row", "column")):
        align = "justify-items" if axis == "column" else "align-items"
        if "grid-template-" + axis + "s" in parent or align in parent:
            continue
        fixed = parent.get("grid-template-" + other + "s", "")
        if (re.fullmatch(rf"repeat\({len(lines)}, *[1-9]\d*px\)", fixed) or
                len(fixed.split()) == len(lines) and all(re.fullmatch(r"[1-9]\d*px|auto", t)
                                                        for t in fixed.split())):
            return axis, boxes.root_box(parent, {"width": "800px"} if flush else {})
    return None


def verify(parent, line, axis, minimum, shared=None, intrinsic=None):
    """minimum is None for an unmeasured native label, never a guess."""
    main = "height" if axis == "row" else "width"
    constrained = {"min-" + main, "max-" + main, "box-sizing"}
    if shared and shared[0] == axis and main not in line and minimum is not None:
        # A negative leading margin expands the stretched border box;
        # keep it on the native line so layout also moves its origin.
        low = "margin-" + boxes.SIDES[main][0]
        margin = boxes.px(line.get(low, "0px"))
        if (margin <= 0 and not constrained & (parent.keys() | line.keys()) and
                not any(k != low and (k.startswith(("margin-", "padding-")) or
                        k.startswith("border-") and k.endswith("-width")) for k in line)):
            room = shared[1].get(main)
            if room is not None and minimum + margin <= room:
                return
    if constrained & (parent.keys() | line.keys()) or any(
            k.startswith(("margin-", "padding-")) or k.endswith("-width") and k.startswith("border-")
            for k in line):
        raise ValueError("constrained or decorated flex reference track")
    if intrinsic and axis == "column" and line.get("width") == intrinsic:
        return
    if main in line:
        space = float("inf") if line[main] == "max-content" else boxes.px(line[main])
    elif main == "height" and main not in parent and (
            parent.get("grid-template-rows", "auto") in ("auto", "max-content") and
            parent.get("grid-auto-rows", "auto") == "auto"):
        return
    else:
        space = fixed_area(parent, line, axis)
        if (space is None and main == "width" and parent.get("width") == "max-content" and
                not parent.keys() & {"grid-template-columns", "grid-auto-columns"}):
            return
    if space != float("inf") and (space is None or minimum is None or minimum > space):
        raise ValueError("possibly shrinking flex reference line")
