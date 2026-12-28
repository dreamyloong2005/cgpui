"""Composite the live control row and the two separately measured floated inputs."""
from math import isfinite, floor, ceil

from .row_ink_control import _paint


def _parse(raw):
    kind, payload = raw.split(maxsplit=1)
    if kind != "widgets":
        raise ValueError("missing form controls")
    return payload.split(";")


def _radio(raw, box, offset):
    name, x, y, w, h, radius, edge, stroke, fill = raw.split()
    rect = list(map(float, (x, y, w, h)))
    x, y, w, h = rect
    radius, edge = float(radius), float(edge)
    if (name != "radio" or rect != box or not 0 < edge < w/2 <= 64 or w != h or
            not isfinite(radius) or radius < w/2 or not all(0 <= int(c) <= 0xffffff for c in (stroke, fill))):
        raise ValueError("bad radio draw")
    # Clamp the radius to half the side and sample at 1x pixel centres.
    x += offset
    for row in range(floor(y), ceil(y+h)):
        for col in range(floor(x), ceil(x+w)):
            d2 = (col + .5 - x - w/2)**2 + (row + .5 - y - h/2)**2
            if d2 <= (w/2)**2:
                rgb = int(fill if d2 < (w/2-edge)**2 else stroke)
                yield _paint("R", [col, row, 1, 1], rgb)


def _draw(field, radio, boxes, offset=0):
    x, y, w, h, rgb, glyphs = field.split(maxsplit=5)
    rect = list(map(float, (x, y, w, h)))
    if rect != boxes[0] or not glyphs.startswith("G ") or not 0 <= int(rgb) <= 0xffffff:
        raise ValueError("incorrect text input")
    commands = [_paint("R", rect, int(rgb)), glyphs, *_radio(radio, boxes[1], offset)]
    return " ".join([str(len(commands)), *commands])


def streams(raw, frames, probes, target):
    field, radio = _parse(raw)
    (first,), (second,) = probes
    text, tail = _parse(first)
    head, other = _parse(second)
    if tail or head or target[1][:2] != [0, 0]:
        raise ValueError("mixed isolated controls")
    fixed = [target[1], [0, 0, *target[2][2:]]]
    return _draw(field, radio, frames[1:]), _draw(text, other, fixed, target[2][0])
