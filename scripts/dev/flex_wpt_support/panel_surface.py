"""1x CSS panel compositor. Clip after laying out every strip in document order."""
from math import isfinite

from .reference_pixels import WIDTH, HEIGHT


def tile(rect, fill):
    x, y, w, h = rect
    if not all(map(isfinite, rect)) or min(w, h) < 0:
        raise ValueError("invalid panel pixels")
    if w > 0 and h > 0:
        yield [x, y, w, h, fill]


def document(tiles, origin):
    # Clip only after recording the complete isolated ink (including x/y < 0).
    for x, y, w, h, rgb in tiles:
        x, y = x + origin[0], y + origin[1]
        left, top, right, bottom = max(0, x), max(0, y), min(WIDTH, x+w), y+h
        if right > left and bottom > top:
            yield [left, top, right-left, bottom-top, rgb]


def viewport(tiles):
    for x, y, w, h, rgb in tiles:
        if y < HEIGHT:
            yield [x, y, w, min(h, HEIGHT-y), rgb]


def sides(rect, widths, color, style="solid"):
    x, y, w, h = rect
    t, r, b, l = widths
    if t+b > h or l+r > w:
        raise ValueError("overlapping panel edges")
    if style == "solid":
        for side in ([x, y, w, t], [x+w-r, y+t, r, h-t-b],
                     [x, y+h-b, w, b], [x, y+t, l, h-t-b]):
            yield from tile(side, color)
        return
    if min(widths) <= 0 or len(set(widths)) != 1 or style not in ("dashed", "dotted"):
        raise ValueError("expected uniform dashed or dotted edges")
    # CSS Backgrounds §4 leaves dash length and spacing UA-dependent.
    # One local stroke policy for both independently placed boxes.
    for length, horizontal in ((w, True), (h, False)):
        unit = t if style == "dotted" else 3*t
        n = max(1, round((length / unit - 1) / 2))
        for i in range(0, 2*n+1, 2):
            a = round(i * length / (2*n+1))
            d = round((i+1) * length / (2*n+1)) - a
            if horizontal:
                yield from tile([x+a, y, d, t], color)
                yield from tile([x+a, y+h-b, d, b], color)
            else:
                yield from tile([x, y+a, l, d], color)
                yield from tile([x+w-r, y+a, r, d], color)


def origins(case, frames):
    surface = case["surface"]
    if "strut_flow" in surface:
        from . import strut_surface
        yield from strut_surface.origins(surface["strut_flow"], frames)
    elif surface.get("strips"):
        flow = case["flow"]
        x, y = flow["origin"]
        for panel, gap in zip(frames, flow["gaps"], strict=True):
            yield x, y
            if flow.get("vertical"):
                x += panel[0][2] + gap
                if x > WIDTH-8:
                    raise ValueError("wrapping strip floats")
            else:
                y += panel[0][3] + gap
    else:
        step = surface["step"]
        columns = (WIDTH-16) // (3 * step) * 3
        if columns < 3:
            raise ValueError("invalid auto-fill columns")
        slot = 0
        for i in range(len(frames)):
            if i in surface["reset"]:
                slot += (-slot) % columns
            yield 8 + slot % columns * step, 8 + slot // columns * surface["row"]
            slot += 1
