"""Build reference ink from the fixed-width, centered-cell and stretched-column controls."""
from . import self_ink_text, sizing_ink_rings
from .sizing_ink_stream import Plane


def _ahem(item, frame):
    x, y, w, h = frame
    em = item["ahem"]
    if item["style"].get("writing-mode") == "vertical-rl":
        if " " in item["text"]:
            raise ValueError("unexpected vertical Ahem break")
        yield [x+w-em, y, em, len(item["text"])*em, 0]
        return
    used = 0
    for word in item["text"].split():
        width = len(word)*em
        if used and used+em+width > w:
            y += em
            used = 0
        if used:
            used += em
        yield [x+used, y, width, em, 0]
        used += width


def _border(frame, edge, rgb):
    x, y, w, h = frame
    yield [x, y, edge, h, rgb]
    yield [x+w-edge, y, edge, h, rgb]
    yield [x+edge, y, w-2*edge, edge, rgb]
    yield [x+edge, y+h-edge, w-2*edge, edge, rgb]


def paint(items, frames, probes):
    plane = Plane()
    outer = frames[0] if items[0]["style"].get("overflow") == "auto" else None
    for item, frame in zip(items, frames, strict=True):
        if item["fill"] != -1:
            plane.tiles([[*frame, item["fill"]]])
        edge = item["widths"][0]
        if item["radius"]:
            ring = dict(bounds=frame, radius=frame[2]*item["radius"]/100, width=edge, rgb=item["edge"])
            plane.rings.append(ring)
            plane.tiles(sizing_ink_rings.control(ring))
        elif edge:
            plane.tiles(_border(frame, edge, item["edge"]))
        if item.get("ahem"):
            plane.tiles(_ahem(item, frame), ahem=True)
        elif item.get("text"):
            clip = frame if item["style"].get("overflow") == "hidden" else outer
            for stream in self_ink_text.labels(item, frame, probes, None):
                tokens = iter(stream.split())
                if next(tokens, "") != "G":
                    raise ValueError("missing sizing atlas label")
                plane.glyph(tokens, list(map(float, clip)) if clip else None)
                if next(tokens, None) is not None:
                    raise ValueError("extra sizing atlas data")
    return plane
