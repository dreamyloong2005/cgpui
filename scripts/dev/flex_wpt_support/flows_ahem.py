"""Opaque Ahem X runs, transparent measurement labels and ordinary block controls."""
import re

from .position_style import PALETTE, px


def style(node):
    s = dict(node["style"])
    if "font" in s:
        match = re.fullmatch(r"(\d+px)/1 Ahem", s.pop("font"))
        if not match:
            raise ValueError("expected a square Ahem line")
        s.update({"font-size": match[1], "line-height": match[1], "font-family": "Ahem"})
    for name in ("min", "max"):
        if (key := name + "-block-size") in s:
            if "writing-mode" in s:
                raise ValueError("unexpected vertical logical minimum")
            s[name + "-height"] = s.pop(key)
    return s


def run(node, s):
    text = node["text"]
    ink = PALETTE[s["color"]]
    if (not re.fullmatch("X(?:[ \0]X)*", text) or s.get("font-family") != "Ahem"
            or s.get("line-height", s["font-size"]) != s["font-size"] or node["children"]
            or ink is not None and (" " in text or s.get("background") != s["color"])):
        raise ValueError("unmodeled Ahem label")
    return dict(em=px(s["font-size"]), lines=1 + text.count("\0"), ink=ink,
                scroll=s.get("overflow") == "auto")


def glyphs(meta, rect):
    x, y, w, h = rect
    size = meta["em"]
    if meta["ink"] is not None:
        if meta["scroll"] and (w < size or h < meta["lines"] * size):
            raise ValueError("Ahem control would scroll")
        for line in range(meta["lines"]):
            yield [x, y + line * size, size, size, meta["ink"]]


def expected(node):
    s = style(node)
    label = run(node, s)
    if s.keys() - {"font-family", "font-size", "line-height", "color", "background",
                   "background-color", "width"} or label["lines"] != 1:
        raise ValueError("unexpected Ahem control")
    advance = len(node["text"]) * label["em"]
    width = advance if s["width"] == "max-content" else px(s["width"])
    if width < advance:
        raise ValueError("reference requires wrapping")
    ink = PALETTE[s.get("background", s.get("background-color"))]
    return [[0, 0, width, label["em"], ink]]
