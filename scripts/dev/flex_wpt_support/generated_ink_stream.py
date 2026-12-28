"""Preserve native paint order, including blockified siblings and anonymous text."""
from hashlib import sha256
from math import ceil

from . import flow_figure_draws, panel_surface, visual_pixels
from .self_ink_stream import _glyph, _rectangles


def _commands(items, stream):
    tokens = iter(stream.split())
    count = int(next(tokens, ""))
    if not 0 <= count <= 128:
        raise ValueError("invalid generated paint count")
    edge = items[0]["edge"]
    for _ in range(count):
        tag = next(tokens, "")
        if tag == "G":
            yield _glyph(tokens, 0, 0)
            continue
        width = float(next(tokens, "")) if tag == "B" else None
        x, y, w, h, color = visual_pixels._rect(tokens)
        rgb = int.from_bytes(color, "big")
        if tag == "R":
            yield from _rectangles([[x, y, w, h, rgb]], 0, 0)
        elif tag == "B" and edge and width == edge[0]:
            yield from _rectangles(panel_surface.sides([x, y, w, h], [width]*4, rgb, edge[1]), 0, 0)
            edge = None
        else:
            raise ValueError("invalid generated brush")
    if edge or next(tokens, None) is not None:
        raise ValueError("missing or extra generated ink")


def observe(items, frames, stream):
    if any("resource" in i for i in items):
        case = dict(surface=dict(figure=items))
        _, images, rects = flow_figure_draws.observe(case, frames, stream)
        return _rectangles(rects, 0, 0), images
    return _commands(items, stream), []


def render(viewport, frames, commands):
    commands = list(commands)
    if commands:
        stream = " ".join([str(len(commands)), *commands])
        return visual_pixels.render(viewport, stream, expanded_strokes=True, text_spaces=True)
    # A whitespace-only flex row with no height generates no visible ink.
    # Compare on a single blank row with the compositor's normal padding.
    if not 0 < viewport[2] <= 2048 or viewport[3] != 1 or any(r[3] != 0 for r in frames):
        raise ValueError("missing generated paint")
    w, h = ceil(viewport[2]) + 16, 17
    png = visual_pixels._png(w, h, b"\xff" * (3*w*h))
    return png, dict(sha256=sha256(png).hexdigest(), glyph_runs=[], rectangles=[])
