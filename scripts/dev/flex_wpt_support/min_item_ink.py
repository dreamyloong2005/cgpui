"""Observe the bordered item and the actual clip of its overflowing child."""
from math import isfinite

from .panel_surface import sides
from .replaced_ink_control import snap
from .square_border import clipped


def _clip(values):
    flag = int(next(values, ""))
    if flag == 0:
        return None
    clip = [float(next(values, "")) for _ in range(4)]
    if flag != 1 or not all(map(isfinite, clip)) or min(clip[2:]) < 0:
        raise ValueError("invalid native minimum item clip")
    return clip


def observe(subject, frames, drawing):
    outer, item, child = frames
    _, brush, leaf = subject["items"]
    tokens = iter(drawing.split())

    def numbers(n):
        return [float(next(tokens, "")) for _ in range(n)]

    if numbers(3) != [*outer[2:], 2] or numbers(4) != item or next(tokens, "") != "B":
        raise ValueError("different host size, item bounds or paint command")
    edge, style, stroke = brush["edge"]
    if numbers(3) != [edge, stroke, -1]:
        raise ValueError("different item stroke")
    border_clip = _clip(tokens)
    if numbers(4) != child or int(next(tokens, "")) != leaf["fill"]:
        raise ValueError("different descendant bounds or color")
    clip = _clip(tokens)
    if next(tokens, None) is not None:
        raise ValueError("extra minimum item fields")
    draws = [dict(kind="border", bounds=item, rgb=stroke, width=edge, style=style, clip=border_clip),
             dict(kind="fill", bounds=child, rgb=leaf["fill"], clip=clip)]
    ink = []
    for x, y, w, h, rgb in sides(snap(item), [edge]*4, stroke, style):
        ink.extend(clipped([x, y, w, h], rgb, border_clip))
    ink.extend(clipped(snap(child), leaf["fill"], clip))
    return draws, [], ink
