"""Compare native table geometry, label origins, clips and opaque stacking."""
from .square_raster import draw


def _behind(items, frames, offset):
    # A negative-z child of a non-stacking block paints below its opaque
    # background. Keep the child's entire ink, including any overflow.
    if (not items[1].get("behind") or items[0]["fill"] is None or items[0]["edges"] or
            any(i.get("parent") == 0 for i in items[2:]) or any(i.get("clip") for i in items)):
        raise ValueError("non-isolated negative table stack")
    ink = draw(frames, items, 0, offset)
    if not ink:
        raise ValueError("empty opaque stacking root")
    return ink[1:] + ink[:1]


def page(layers, results, advances=()):
    ink, labels, top = [], [], 0
    for layer, frames in zip(layers, results, strict=True):
        items = layer["ink"]
        negative = any(i.get("behind") for i in items)
        ink.extend(_behind(items, frames, top) if negative else draw(frames, items, 0, top))
        for style, (x, y, w, h) in zip(items, frames, strict=True):
            if style.get("dashed"):
                labels.append(dict(dashed=style["edges"], rect=[x, y+top, w, h]))
            label = style.get("label")
            if not label or label["text"] == "\xa0":
                continue
            if negative:
                l, t, rw, rh = frames[0]
                if "advance" in style:
                    w = advances[style["advance"]]
                if l <= x and t <= y and x+w <= l+rw and y+h <= t+rh:
                    continue
            # A nonblank label clipped by a zero-width table cell is invisible.
            p = style["parent"]
            while p >= 0 and not items[p].get("clip"):
                p = items[p]["parent"]
            if p < 0 or frames[p][2] > 0:
                labels.append(dict(label, at=[x, y+top]))
        top += frames[0][3] + layer["gap"]
    return ink, labels
