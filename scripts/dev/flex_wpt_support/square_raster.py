"""Rectangular image, hard-stop gradient and overflow evidence from native frames."""
import re

from .geometry_dimensions import pixels


def gradient(raw, color):
    match = re.fullmatch(r"linear-gradient\((rgb\([^)]+\)) (\d+)%\, (rgb\([^)]+\)) \2%\)", raw)
    if not match and raw.startswith("linear-gradient(") and raw.endswith("px)"):
        parts = raw[len("linear-gradient("):-1].split("px, ")
        stops = []
        for part in parts:
            rgb, position = part.removesuffix("px").rsplit(" ", 1)
            if not position.isdigit() or not rgb.startswith("rgb("):
                raise ValueError("invalid gradient stop")
            stops.append([int(position), color(rgb)])
        if len(stops) < 2 or stops[0][0] != 0:
            raise ValueError("incomplete gradient")
        return dict(stops=stops)
    if not match or not 0 <= int(match[2]) <= 100:
        raise ValueError("unsupported gradient")
    return color(match[1]), color(match[3]), int(match[2]) / 100


def spans(rect, style, frames):
    x, y, w, h = rect
    if min(w, h) < 0:
        raise ValueError("negative rectangle")
    if "gradient" in style:
        if isinstance(style["gradient"], dict):
            stops = style["gradient"]["stops"]
            if stops[-1][0] != h:
                raise ValueError("different gradient height")
            for (a, left), (b, right) in zip(stops, stops[1:]):
                if not a < b or left != right and b-a != 1:
                    raise ValueError("expected solid bands or a one-pixel transition")
                # Opaque legacy sRGB stops, sampled at the pixel center.
                mid = bytes((l+r+1)//2 for l, r in zip(left.to_bytes(3, "big"), right.to_bytes(3, "big")))
                yield [x, y+a, w, b-a, int.from_bytes(mid, "big")]
            return
        a, b, split = style["gradient"]
        yield [x, y, w, h*split, a]
        yield [x, y+h*split, w, h*(1-split), b]
    elif "image_padding" in style:
        parent = frames[style["parent"]]
        raw, vertical = style["image_padding"]
        left = float(raw[:-1])*parent[3 if vertical else 2]/100 if raw.endswith("%") else pixels(raw)
        if not 0 <= left <= w:
            raise ValueError("image padding exceeds box")
        yield [x+left, y, w-left, h, style["fill"]]
    elif style["fill"] is not None:
        yield [x, y, w, h, style["fill"]]
    if "word" in style:
        yield [x, y, *style["word"], style.get("word_color", style["fill"])]
    for side, (n, rgb) in style["edges"].items():
        if rgb is None:
            continue
        yield [x + (w-n if side == "right" else 0), y + (h-n if side == "bottom" else 0),
               n if side in ("left", "right") else w, n if side in ("top", "bottom") else h, rgb]


def draw(rects, styles, dx, dy):
    if len(rects) != len(styles):
        raise ValueError("missing diagram frame")
    commands = []
    for i, (frame, paint) in enumerate(zip(rects, styles, strict=True)):
        for x, y, w, h, rgb in spans(frame, paint, rects):
            parent = i if paint.get("clip") and "word" in paint else paint.get("parent", 0 if i else -1)
            while parent >= 0:
                ancestor = styles[parent]
                if ancestor.get("clip"):
                    if ancestor["edges"]:
                        raise ValueError("bordered clip not supported")
                    cx, cy, cw, ch = rects[parent]
                    right, bottom = min(x+w, cx+cw), min(y+h, cy+ch)
                    x, y = max(x, cx), max(y, cy)
                    w, h = max(0, right-x), max(0, bottom-y)
                parent = ancestor.get("parent", -1)
            if w and h:
                if paint.get("stack") and any(
                        x < l+a and l < x+w and y < t+b and t < y+h for l, t, a, b, _ in commands):
                    raise ValueError("overlapping stack requires native paint")
                commands.append([x, y, w, h, rgb])
    return [[x+dx, y+dy, w, h, rgb] for x, y, w, h, rgb in commands]
