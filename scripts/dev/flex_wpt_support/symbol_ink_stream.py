"""Check actual image draws and compose premultiplied SVG pixels with the row."""
from . import flow_figure_draws, visual_pixels
from .replaced_ink_control import snap


def observe(panel, actual, raw):
    boxes, items = actual, panel["items"]
    if panel["wrapper"]:
        # The intrinsic probe's coordinates are local. During drawing the
        # same tree is placed at the inner corner of the enclosing block.
        x, y, w, h = actual[0]
        boxes = [[x, y, w+2, h+2], *[[l+1, t+1, a, b] for l, t, a, b in actual]]
        items = [dict(fill=None, edge=[1, "solid", panel["border"]]), *items]
    source = dict(surface=dict(figure=items))
    draws, images, _ = flow_figure_draws.observe(source, boxes, raw)
    border, image = draws
    if border["kind"] != "border" or image["kind"] != "image" or images != [image]:
        raise ValueError("missing SVG image or surrounding stroke")
    return draws, images


def texture(raw, bounds):
    width, height, tokens = raw.split()
    w, h = int(width), int(height)
    rgba = bytes.fromhex(tokens)
    if ([w, h] != bounds[2:] or min(w, h) <= 0 or max(w, h) > 128 or len(rgba) != 4*w*h
            or not any(rgba[3::4])):
        raise ValueError("empty or invalid SVG bitmap")
    return rgba


def _rows(rgba, bounds):
    left, top, w, h = snap(bounds)
    if len(rgba) != w*h*4:
        raise ValueError("wrong SVG viewport")
    for y in range(h):
        start = 0
        for x in range(w):
            pos = (y*w+x)*4
            pixel = rgba[pos:pos+4]
            if x+1 < w and pixel == rgba[pos+4:pos+8]:
                continue
            if max(pixel[:3]) > pixel[3]:
                raise ValueError("non-premultiplied SVG texture")
            if pixel[3]:
                rgb = [c+255-pixel[3] for c in pixel[:3]]
                yield " ".join(map(str, ["R", left+start, top+y, x-start+1, 1, *rgb]))
            start = x+1


def render(view, bounds, edge, image, rgba, glyph):
    stroke = " ".join(map(str, ["B", edge[0], *bounds, *edge[2].to_bytes(3, "big")]))
    parts = [stroke, *_rows(rgba, image)]
    if glyph:
        parts.append(glyph)
    return visual_pixels.render(view, " ".join([str(len(parts)), *parts]), expanded_strokes=True)
