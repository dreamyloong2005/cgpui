"""Rasterize real CGPUI commands, including dotted CSS and rounded toggle strokes."""
from hashlib import sha256
from math import isfinite

from . import panel_surface, reference_pixels, visual_pixels
from .row_ink_control import _paint


def solid(panel, items, **details):
    image = reference_pixels.raster(items)
    if not items or image.count(255) == len(image):
        raise ValueError("no visible form pixels")
    return image, dict(sha256=sha256(image).hexdigest(), width=reference_pixels.WIDTH,
                       height=reference_pixels.HEIGHT, rectangles=items, glyph_runs=[],
                       widgets=panel["widgets"], **details)


def toggle(panel, box, raw):
    name, left, top, w, h, r, edge, stroke, fill = raw.split()
    rect = list(map(float, [left, top, w, h]))
    x, y, w, h = rect
    stroke, fill, radius, edge = int(stroke), int(fill), float(r), float(edge)
    if (panel["widgets"] != [name] or name not in ("checkbox", "radio") or box != rect or
            not isfinite(radius) or not 0 < 2*edge < w == h or
            not all(v.is_integer() and 0 <= v <= 512 for v in rect) or
            (radius < w/2 if name == "radio" else radius != 0)):
        raise ValueError("unexpected native indicator")
    tiles = []
    if radius == 0:
        tiles.append(rect + [fill])
        tiles.extend(panel_surface.sides(rect, [edge]*4, stroke))
    else:
        # Clamp the four equal radii to half the side, then sample both
        # the outer and inner circle at pixel centres, as for square borders.
        for row in range(int(h)):
            for col in range(int(w)):
                d2 = (col + .5 - w/2)**2 + (row + .5 - h/2)**2
                if d2 <= (w/2)**2:
                    color = fill if d2 < (w/2-edge)**2 else stroke
                    tiles.append([x+col, y+row, 1, 1, color])
    pixels, report = solid(panel, tiles)
    report["rectangles"] = [dict(bounds=rect, radius=radius, border=edge, stroke=stroke, fill=fill)]
    return pixels, report


def _dotted(stream, brush):
    count, op, edge, x, y, w, h, r, g, b, tail = stream.split(maxsplit=10)
    rgb = int.from_bytes(bytes(map(int, [r, g, b])), "big")
    if op != "B" or [int(edge), rgb] != brush["border"]:
        raise ValueError("missing dotted control border")
    tiles = panel_surface.sides(list(map(float, [x, y, w, h])), [int(edge)]*4, rgb, "dotted")
    dots = [_paint("R", box, ink) for *box, ink in tiles]
    return " ".join([str(int(count)-1+len(dots)), *dots, tail])


def stream(panel, raw):
    editors = sum(v in ("text", "textarea") for v in panel["widgets"])
    buttons = panel["widgets"].count("button")
    if editors or buttons:
        tag, carets, spaces, raw = raw.split(maxsplit=3)
        if tag != "idle" or (int(carets), int(spaces)) != (editors, buttons):
            raise ValueError("missing inactive form controls")
    if panel["items"][0].get("rule") == "dotted":
        raw = _dotted(raw, panel["items"][0])
    image, side = visual_pixels.render([0, 0, 800, 600], raw, expanded_strokes=True, text_spaces=True)
    if side["glyph_runs"] != panel["labels"] or not side["rectangles"]:
        raise ValueError("missing control chrome or text")
    side.update(widgets=panel["widgets"], idle_carets=editors, blank_struts=buttons)
    return image, side
