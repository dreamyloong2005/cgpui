"""Decode the complete native paint stream, including blank canvas destinations."""
from math import isfinite

from .panel_surface import sides


def near(a, b):
    return all(abs(x-y) <= .0001 for x, y in zip(a, b, strict=True))


def _commands(panel, frames):
    letters = []
    for item, box in zip(panel["items"], frames, strict=True):
        edge = item["edge"]
        if edge:
            yield "B", box, item
        elif item["fill"] is not None:
            yield "R", box, item
        if "resource" in item:
            x, y, w, h = box
            yield "I", [x+edge, y+edge, w-2*edge, h-2*edge], item["resource"]
        if "text" in item:
            letters.extend(("R", None, item) for _ in item["text"].split())
    # The host records its inline runs after painting the box tree.
    yield from letters


def observe(panel, frames, raw):
    tokens = iter(raw.split())
    count = int(next(tokens, ""))
    draws, tiles, images, letters = [], [], [], []
    for tag, box, item in _commands(panel, frames):
        bounds = [float(next(tokens, "")) for _ in range(4)]
        if (not all(map(isfinite, bounds)) or min(bounds[2:]) <= 0 or
                (box is not None and not near(bounds, box)) or next(tokens, "") != tag):
            raise ValueError("incorrect content command, order or bounds")
        if tag == "B":
            edge, rgb, fill = (int(next(tokens, "")) for _ in range(3))
            if edge != item["edge"] or rgb != item["stroke"] or (None if fill == -1 else fill) != item["fill"]:
                raise ValueError("different content border or background")
            draw = dict(kind="border", bounds=bounds, width=edge, rgb=rgb, fill=fill, clip=None)
            if fill != -1:
                tiles.append(bounds + [fill])
            tiles.extend(sides(bounds, [edge]*4, rgb))
        elif tag == "I":
            asset = int(next(tokens, ""))
            size = [float(next(tokens, "")) for _ in range(2)]
            if asset != 1 or size != item["size"] or item["source"] != "canvas" or item["rgb"] is not None:
                raise ValueError("incorrect blank canvas")
            draw = dict(kind="image", bounds=bounds, size=size, id=asset, clip=None, source="canvas", rgb=None)
            images.append(draw)
        else:
            rgb = int(next(tokens, ""))
            if rgb != item["ink" if box is None else "fill"]:
                raise ValueError("incorrect content ink")
            draw = dict(kind="ahem" if box is None else "fill", bounds=bounds, rgb=rgb)
            if box is None:
                letters.append(draw)
            tiles.append(bounds + [rgb])
        draws.append(draw)
    if not count or count != len(draws) or next(tokens, None) is not None:
        raise ValueError("incomplete content paint stream")
    return draws, tiles, images, letters
