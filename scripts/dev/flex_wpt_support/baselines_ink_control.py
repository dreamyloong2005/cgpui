"""Paint the reference inline control relative to its own baseline marker."""
from math import isfinite

from . import panel_surface, self_ink_stream, self_ink_strokes
from .row_ink_atlas import word


def _border(panel, frame):
    x, y, w, h = frame
    edges, color = panel["widths"], panel["edge"]
    if len(set(edges)) == 1:
        yield from panel_surface.sides(frame, edges, color, "dotted")
    else:
        bottom = edges[2]
        yield from self_ink_strokes.patterned([x, y+h-bottom, w, bottom], color, "x")


def stream(panel, frames, probes):
    host = frames[2]
    yield from self_ink_stream._rectangles([host + [panel["fill"]]], 0, 0)
    if panel["edge"] >= 0:
        yield from self_ink_stream._rectangles(_border(panel, host), 0, 0)
    for item, rect in zip(panel["items"], frames[3:], strict=True):
        if item is None:
            if rect:
                raise ValueError("visible label omitted")
            continue
        # In the isolated inline host the absolutely positioned sibling
        # at top:0 shares the content origin, but contributes no baseline.
        if item.get("absolute"):
            if rect or len(panel["items"]) != 2:
                raise ValueError("invalid out-of-flow label")
            rect = [a+b for a, b in zip(host[:2], item["absolute"], strict=True)]
        x, y = rect[:2]
        if "ahem" in item:
            em = item["ahem"]
            yield from self_ink_stream._rectangles([[x, y, em, em, 0]], 0, 0)
        else:
            width, height, atlas = next(probes, "").split(" ", 2)
            w, h = float(width), float(height)
            if not isfinite(w+h) or min(w, h) <= 0:
                raise ValueError("invalid inline glyph size")
            line = item["height"] if item["height"] is not None else h
            yield word(atlas, item["text"], x, y + (line-h)/2)
