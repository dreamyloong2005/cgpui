"""Position independent masks within the fixed-size reference spans."""
from math import isfinite

from .row_ink_atlas import word


def label(item, rect, probes):
    x, y, w, h = rect
    if "ahem" in item:
        em = item["ahem"]
        width = em * len(item["text"])
        if width > w or em > h:
            raise ValueError("unexpected Ahem overflow")
        return " ".join(map(str, ["R", x, y, width, em, *item["ink"].to_bytes(3, "big")]))
    a, b, atlas = next(probes, "").split(maxsplit=2)
    width, height = float(a), float(b)
    if not all(isfinite(n) and 0 < n <= 512 for n in (width, height)):
        raise ValueError("invalid formatted word metrics")
    if item["align"] == "center":
        x += (w-width)/2
        y += (h-height)/2
    elif item["align"] == "right":
        x += w-width
    return word(atlas, item["text"], x, y, item["ink"])
