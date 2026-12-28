"""Decode a complete native table PaintList, retaining stack order and clips."""
from collections import Counter
from math import isfinite

from . import panel_surface, self_ink_stream, square_border, table_ink_glyphs


def _brushes(items, frames):
    clips = []
    for item, rect in zip(items, frames, strict=True):
        parent = item["parent"]
        clip = clips[parent] if parent >= 0 else None
        if item.get("clip"):
            # These fixtures have no inter-panel clip and only nested cells
            # wholly inside the outer table, in the first panel.
            clip = tuple(rect)
        clips.append(clip)
        fill = item["fill"]
        if item["edges"]:
            (width, rgb), = {tuple(v) for v in item["edges"].values()}
            if len(item["edges"]) != 4:
                raise ValueError("non-uniform table stroke")
            yield (fill if fill is not None else -1, width, rgb, clip)
        elif fill is not None:
            yield (fill, 0, -1, clip)
        if label := item.get("label"):
            if label["font"].get("font-family") == "Ahem":
                yield (label["color"], 0, -1, clip)
            elif text := label["text"].strip():
                yield (text, label["color"], clip)


def _rect(tokens):
    rect = tuple(float(next(tokens, "")) for _ in range(4))
    if min(rect[2:]) < 0 or not all(isfinite(v) and abs(v) <= 4096 for v in rect):
        raise ValueError("invalid table paint bounds")
    return rect


def _box(tokens, clip, styles):
    rect = _rect(tokens)
    fill, width, edge = int(next(tokens, "")), float(next(tokens, "")), int(next(tokens, ""))
    if (not 0 <= width <= min(rect[2:])/2 or min(fill, edge) < -1 or
            not 0 <= max(fill, edge) <= 0xffffff or (edge == -1) != (width == 0) or float(next(tokens, "")) != 1):
        raise ValueError("invalid table stroke")
    tiles = list(square_border.clipped(rect, fill, clip)) if fill >= 0 else []
    if width:
        if clip:
            raise ValueError("unsupported clipped table border")
        tiles.extend(panel_surface.sides(rect, [width]*4, edge, next(styles, "")))
    return (fill, width, edge, clip), self_ink_stream._rectangles(tiles, 0, 0)


def decode(stream, items, frames):
    count, *commands = stream.split(";")
    palette = Counter(_brushes(items, frames))
    if not int(count) == len(commands) == palette.total():
        raise ValueError("missing or extra table paint")
    styles = iter("dashed" if p.get("dashed") else "solid" for p in items if p["edges"])
    output, glyphs, clips = [], [], []
    for raw in commands:
        tokens = iter(raw.split())
        tag = next(tokens, "")
        clip = None
        if tag == "C":
            clip = _rect(tokens)
            clips.append(clip)
            tag = next(tokens, "")
        if tag == "G":
            key, command = table_ink_glyphs.label(tokens, clip)
            glyphs.append(key[0])
            if command:
                output.append(command)
        elif tag == "R":
            key, tiles = _box(tokens, clip, styles)
            output.extend(tiles)
        else:
            raise ValueError("unexpected table paint")
        if not palette[key] or next(tokens, None) is not None:
            raise ValueError("invalid table brush or clip")
        palette[key] -= 1
    return output, dict(commands=len(commands), clips=clips, glyphs=glyphs)
