"""Scroll the reference's unscrolled inline/block sequence and paint its own CSS."""
from math import isfinite

from . import panel_surface, row_ink_atlas, scroll_fixed_ink_control


def placement(plan):
    root, axis = plan["size"], plan["axis"]
    edge = plan["border"][0]
    client = [edge, edge, root[2]-2*edge, root[3]-2*edge]
    distance = plan["extent"] - client[axis+2]
    items, initial = plan["items"], plan["initial"]
    start, end = (initial[i["text"]][axis] for i in (items[0], items[-1]))
    if distance < 0 or start == end:
        raise ValueError("invalid scroll sequence")
    lo, hi = (-distance, 0) if start > end else (0, distance)
    offset = [0, 0]
    requested = plan["delta"].get(("Left", "Top")[axis], 0)
    offset[axis] = max(lo, min(hi, requested))
    return client, offset


def _border(rect, border):
    width, rgb = border
    return panel_surface.sides(rect, [width]*4, rgb)


def paint(plan, masks):
    clip, offset = placement(plan)
    x, y, w, h = clip
    rects = list(_border(plan["size"], plan["border"]))
    glyphs = []
    for item in plan["items"]:
        name = item["text"]
        left, top, width, height = plan["initial"][name]
        rect = [left-offset[0], top-offset[1], width, height]
        for draw in _border(rect, item["border"]):
            rects.extend(scroll_fixed_ink_control._crop(draw, (x, y, x+w, y+h)))
        space, advance, line, atlas = masks[name].split(maxsplit=3)
        if not all(isfinite(v) and 0 < v <= 256 for v in map(float, (space, advance, line))):
            raise ValueError("invalid isolated matrix digit")
        cx, cy = rect[0]+width/2, rect[1]+height/2
        if item["vertical"]:
            cx, cy = cy, -cx
        glyphs.append(row_ink_atlas.word(atlas, name, cx-float(advance)/2, cy-float(line)/2,
                                         sideways=item["vertical"]))
    return rects, list(map(float, clip)), offset, glyphs
