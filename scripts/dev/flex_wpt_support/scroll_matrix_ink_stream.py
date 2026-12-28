"""Decode all observed strokes and apply the scrollport clip to the original glyph quads."""
from . import self_ink_stream, square_border, table_ink_glyphs


def _rect(tokens):
    return [float(next(tokens, "")) for _ in range(4)]


def borders(panel, frames, raw):
    tokens = iter(raw.split())
    w, h = float(next(tokens, "")), float(next(tokens, ""))
    edge = panel["border"][0]
    port = [edge, edge, w-2*edge, h-2*edge]
    if frames[0] != [0, 0, w, h] or int(next(tokens, "")) != len(panel["items"])+1 or min(port[2:]) <= 0:
        raise ValueError("missing matrix strokes")
    rects, clip = [], None
    for i, (item, rect) in enumerate(zip([panel, *panel["items"]], [frames[0], *frames[1::2]], strict=True)):
        bounds = _rect(tokens)
        if bounds != rect or next(tokens, "") != "B":
            raise ValueError("different painted matrix bounds")
        width, ink, fill, cropped = (int(next(tokens, "")) for _ in range(4))
        if [width, ink] != item["border"] or fill != -1 or cropped != int(i > 0):
            raise ValueError("different painted border or clip")
        clip = _rect(tokens) if cropped else None
        if cropped and clip != port:
            raise ValueError("incorrect matrix client clip")
        rects.extend(square_border.clipped(bounds, (width, ink, fill), clip))
    if next(tokens, None) is not None or not clip:
        raise ValueError("extra or missing scrollport data")
    return rects, clip


def image(viewport, items, rects, clip, stream):
    tokens = iter(stream.split())
    if int(next(tokens, "")) != len(items):
        raise ValueError("missing matrix digits")
    commands = list(self_ink_stream._rectangles(rects, 0, 0))
    observed = []
    for item in items:
        if next(tokens, "") != "G":
            raise ValueError("missing matrix run")
        (name, ink, _), mask = table_ink_glyphs.label(tokens, clip)
        if name != item["text"] or ink != 0:
            raise ValueError("different matrix label")
        observed.append(name)
        if mask:
            commands.append(mask)
    if next(tokens, None) is not None:
        raise ValueError("extra scroll glyphs")
    pixels, details = self_ink_stream.image(viewport, commands)
    return pixels, details, observed
