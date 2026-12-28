"""Place isolated ink on the explicit siblings in CSS order, never on the Flex result."""
from math import isfinite

from . import panel_surface, row_ink_atlas
from .self_ink_stream import _rectangles


def _label(cell, rect, raw):
    space, width, height, atlas = raw.split(maxsplit=3)
    if not all(isfinite(v) and 0 < v <= 1024 for v in map(float, (space, width, height))):
        raise ValueError("invalid isolated generated run")
    return row_ink_atlas.word(atlas, cell["text"], rect[0], rect[1] + cell.get("top", 0),
                              cell["ink"], text_spaces=True)


def paint(cells, frames, probes):
    slots = []
    isolated = [next(probes, "") for cell in cells if cell.get("text")]
    label = 0
    for index, (cell, rect) in enumerate(zip(cells, frames, strict=True)):
        mask = None
        if cell.get("text"):
            mask = _label(cell, rect, isolated[cell.get("slot", label)])
            label += 1
        slots.append((index != 0, cell["order"], index, cell, rect, mask))
    for _, _, _, cell, rect, mask in sorted(slots):
        if cell["fill"] is not None:
            yield from _rectangles(panel_surface.tile(rect, cell["fill"]), 0, 0)
        if cell["edge"]:
            width, style, rgb = cell["edge"]
            yield from _rectangles(panel_surface.sides(rect, [width]*4, rgb, style), 0, 0)
        if image := cell.get("resource"):
            # object-fit:fill stretches the pinned, uniform PNG to the
            # CSS content box; the texture itself must keep its intrinsic size.
            if image["rgb"] is None or cell["edge"]:
                raise ValueError("invalid generated image fill")
            yield from _rectangles(panel_surface.tile(rect, image["rgb"]), 0, 0)
        if mask:
            yield mask
