"""Independent, unwrapped Ahem reference text and background markers."""
import re

from . import reference

METRICS = reference.TEXT | {key for key in reference.BORDER if key.endswith("-color")}


def runs(text, style, x, y, width):
    # Ahem letters touch; spaces take one em but have no ink. Hard breaks
    # are supplied by the inert parser, never inferred from a Grid track.
    size = reference.length(style.get("font-size", "16px"))
    ink = reference.color(style.get("color", "rgb(0, 0, 0)"))
    if (not ink or size <= 0 or style.get("font-family", "").lower() != "ahem" or
            reference.length(style.get("line-height", "0px")) != size):
        raise ValueError("unsupported reference text")
    lines = text.split("\0")
    paint = []
    for i, line in enumerate(lines):
        if not re.fullmatch(r"[A-Za-z \t\n\r\f]+", line) or not line.strip():
            raise ValueError("unsupported reference glyphs")
        words = line.split()
        advance = 0
        for word in words:
            w = len(word) * size
            paint.append([x+advance, y+i*size, w, size, *ink])
            advance += size+w
        if width is None or advance-size > width:
            raise ValueError("reference words may wrap")
    return paint, len(lines)*size


def underlay(nodes, styles, root, i, end, width):
    node, style = nodes[i], styles[i]
    if (node["parent"] != root or node["tag"] != "div" or
            style.keys() - METRICS - {"position", "top", "left"} or
            style.get("display", "block") != "block" or style.get("position") != "absolute" or
            not {"left", "top"} <= style.keys()):
        raise ValueError("unsupported Ahem underlay")
    x = reference.length(style["left"])
    y = reference.length(style["top"])
    j = i+1
    while j < end and nodes[j]["parent"] == i:
        if (nodes[j]["tag"] != "br" or nodes[j]["text"] or styles[j].keys() - METRICS
                or styles[j].get("display") != "inline"):
            raise ValueError("unsupported Ahem underlay line break")
        j += 1
    if j-i-1 != node["text"].count("\0"):
        raise ValueError("missing Ahem underlay line break")
    ink, _ = runs(node["text"], style, x, y, width-x)
    return ink, j


def tall_first_line(nodes, styles, root):
    # A single inline-grid whose first row consists entirely of large
    # one-em Ahem boxes establishes the top of the body's first line.
    # Reordering identical font metrics cannot change that origin.
    grid = styles[root]
    if (grid.keys() - METRICS - {"grid-template-columns"} or
            grid.get("grid-template-columns") != "auto auto" or root+1 == len(nodes)):
        return False
    for node, s in zip(nodes[root+1:], styles[root+1:], strict=True):
        if (node["parent"] != root or s.keys() - METRICS - {"order"} or
                not re.fullmatch("[A-Za-z]", node["text"].strip(reference.SPACE)) or
                s.get("font-family", "").lower() != "ahem" or
                s.get("line-height") != s.get("font-size") or
                reference.length(s.get("font-size", "16px")) < 40):
            return False
    return True
