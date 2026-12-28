"""Rasterize fixed control placements separately from the CGPUI stream."""
from .panel_surface import sides


def _boxes(case):
    if "outer" in case:
        yield case["outer"]
    elif "labels" in case:
        # The regular-flow label container is transparent.
        yield None
    if "colors" in case:
        for x, y, w, h, _ in case["expected"]:
            yield [x, y, w, h]
    else:
        # An inline SVG control is one viewport. Original geometry also
        # requires the flex wrapper to match the same intrinsic ratio.
        count = len(case["figure_control"])
        yield from case["expected"][-count:]


def rectangles(case):
    for frame, brush in zip(_boxes(case), case["figure_control"], strict=True):
        if frame is None:
            if any(brush.values()):
                raise ValueError("painted label wrapper")
            continue
        if brush["fill"] is not None:
            yield frame + [brush["fill"]]
        inset = 0
        if edge := brush["edge"]:
            inset, kind, color = edge
            yield from sides(frame, [inset]*4, color, kind)
        if image := brush.get("resource"):
            x, y, w, h = frame
            yield [x+inset, y+inset, w-2*inset, h-2*inset, image["rgb"]]
