"""Decode the actual box/image stream; do not manufacture missing fills."""
from .panel_surface import sides


def _operations(case, frames):
    if "backdrop" in case:
        *box, rgb = case["backdrop"]
        yield "R", box, dict(fill=rgb)
    for box, item in zip(frames, case["surface"]["figure"], strict=True):
        edge = item["edge"]
        if edge:
            yield "B", box, item
        elif item["fill"] is not None:
            yield "R", box, item
        if resource := item.get("resource"):
            x, y, w, h = box
            b = edge[0] if edge else 0
            yield "I", [x+b, y+b, w-2*b, h-2*b], resource


def observe(case, frames, raw, *, snap=None):
    draws, images, rectangles = [], [], []
    tokens = iter(raw.split())
    count = int(next(tokens, ""))
    for tag, box, brush in _operations(case, frames):
        bounds = [float(next(tokens, "")) for _ in range(4)]
        # Snapping relates the 1x reference to the test. The native draw
        # must agree with its own unrounded layout even within one pixel.
        if bounds != box or min(bounds[2:]) <= 0 or next(tokens, "") != tag:
            raise ValueError("incorrect figure paint command, order or content rect")
        rect = snap(bounds) if snap else bounds
        if tag == "I":
            asset = int(next(tokens, ""))
            size = [float(next(tokens, "")) for _ in range(2)]
            if asset != 1 or size != brush["size"]:
                raise ValueError("different figure texture")
            draw = dict(brush, kind="image", bounds=bounds, size=size, id=asset, clip=None)
            images.append(draw)
            if draw["rgb"] is not None:
                rectangles.append(rect + [draw["rgb"]])
        elif tag == "B":
            edge, rgb, fill = (int(next(tokens, "")) for _ in range(3))
            width, style, color = brush["edge"]
            if (edge != width or rgb != color or (None if fill == -1 else fill) != brush["fill"]):
                raise ValueError("invalid native figure stroke or background")
            draw = dict(kind="border", bounds=bounds, rgb=rgb, width=edge, style=style, fill=fill, clip=None)
            if fill != -1:
                rectangles.append(rect + [fill])
            rectangles.extend(sides(rect, [edge]*4, rgb, style))
        else:
            rgb = int(next(tokens, ""))
            if rgb != brush["fill"]:
                raise ValueError("different figure background")
            draw = dict(kind="fill", bounds=bounds, rgb=rgb, clip=None)
            rectangles.append(rect + [rgb])
        draws.append(draw)
    if not count or len(draws) != count or next(tokens, None) is not None:
        raise ValueError("incomplete figure paint stream")
    return draws, images, rectangles
