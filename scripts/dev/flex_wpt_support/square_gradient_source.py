"""Send the authored vertical stops and Ahem word brushes, not the geometry."""
from copy import deepcopy
import re

MODE = "native-gradient-paint-list-rgb"


def _rgb(n):
    return type(n) is int and 0 <= n <= 0xffffff


def _brush(gradient, index):
    if isinstance(gradient, dict):
        stops = gradient["stops"]
        if (not 2 <= len(stops) <= 128 or stops[0][0] != 0 or stops[0][1] != stops[1][1] or
                any(type(pos) is not int or not 0 <= pos <= 2048 or not _rgb(rgb) for pos, rgb in stops) or
                any(a >= b or left != right and b != a+1 for (a, left), (b, right) in zip(stops, stops[1:]))):
            raise ValueError("invalid opaque diagram transition")
        fields = ["bands", index, "transitions", 0, len(stops)]
        return stops[0][1], fields + [n for stop in stops for n in stop]
    a, b, split = gradient
    p = round(split * 100)
    if not _rgb(a) or not _rgb(b) or not 0 < p < 100 or p / 100 != split:
        raise ValueError("invalid relative gradient")
    return a, ["bands", index, "percent", 0, 2, 0, p, a, p, 100, b]


def _nodes(root):
    yield root
    for child in root.get("children", []):
        yield from _nodes(child)


def scene(box, ink):
    root, brushes, band = deepcopy(box), deepcopy(ink), []
    for i, (node, brush) in enumerate(zip(_nodes(root), brushes, strict=True)):
        if "gradient" in brush:
            if band or brush["edges"] or brush["fill"] is not None:
                raise ValueError("ambiguous gradient")
            brush["fill"], band = _brush(brush["gradient"], i)
        if "word" in brush:
            # Pinned Ahem d and ASCII digits have one solid full-em outline.
            rgb = brush["fill"]
            w, h = brush["word"]
            if (not re.fullmatch(r"d[0-9]", brush.get("word_label", "")) or w != 2*h or
                    not _rgb(rgb) or node["word_0"] != w or node["line_height"] != h or
                    node["space_width"] != h or "word_1" in node):
                raise ValueError("unsupported gradient label")
            node.update(glyph_r=rgb >> 16, glyph_g=(rgb >> 8) & 255, glyph_b=rgb & 255)
    if not band:
        raise ValueError("missing gradient")
    return root, brushes, band
