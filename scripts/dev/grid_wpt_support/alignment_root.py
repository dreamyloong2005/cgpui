"""Definite ratio hosts and locally translated, flat gradient backdrops."""
import re

from . import diagram, reference
from .algorithm_diagrams import GRADIENT
from .reftest_header import caption

TILE = re.compile(r"background\s*:\s*linear-gradient\([^{};()]+\)\s+no-repeat\s+"
                  r"(\d+px)\s+(\d+px)\s*/\s*(\d+px)\s+(\d+px)\s*;")


def _gradient(doc, root):
    sheet = doc["css"]
    tile = TILE.search(sheet)
    ink = GRADIENT.fullmatch(root.pop("background-image", ""))
    if (not ink or not tile or len(re.findall(r"\bbackground(?:-\w+)?\s*:", sheet, re.I)) != 2 or
            len(re.findall(r"\bbackground-color\s*:", sheet, re.I)) != 1 or
            any("style" in n["attrs"] for n in doc["nodes"]) or
            root.keys() & (reference.BORDER | {"padding-"+d for d in reference.SIDES})):
        raise ValueError("unsupported background layer")
    x, y, w, h = map(reference.length, tile.groups())
    if (min(w, h) <= 0 or x+w > reference.length(root.get("width", "0px")) or
            y+h > reference.length(root.get("height", "0px"))):
        raise ValueError("clipped gradient")
    dx, dy = (reference.length(root.pop("margin-"+d, "0px")) for d in ("left", "top"))
    return dict(shift_x=dx, shift_y=dy), [[dx+x, dy+y, w, h, *reference.color(ink[1])]]


def request(doc, css, ref, other, name):
    nodes = doc["nodes"]
    head, i = caption(nodes, css)
    if (head != caption(ref, other)[0] or [n["parent"] for n in nodes[i:]] != [-1, i] or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in nodes[i:]) or
            css[i].get("display") != "grid"):
        raise ValueError("unexpected single-item alignment diagram")
    root = dict(css[i])
    if "aspect-ratio" in root:
        if (root.keys() != {"display", "width", "aspect-ratio", "max-width", "align-content", "selected"} or
                css[i+1].keys() != {"width", "height", "background-color", "selected"} or
                any(reference.length(v) <= 0 for v in (root["width"], root["max-width"],
                                                        css[i+1]["width"], css[i+1]["height"]))):
            raise ValueError("unexpected auto-minimum ratio host")
        ratio = root.pop("aspect-ratio")
        row = diagram.request(nodes, [*css[:i], root, css[i+1]], i)
        row.update(property="alignment-ratio", underlying="aspect-ratio:"+ratio)
    else:
        shift, backdrop = _gradient(doc, root)
        row = diagram.request(nodes, [*css[:i], root, css[i+1]], i)
        row["context"].update(shift)
        row["backdrop"] = backdrop
    return row | dict(reference=name, expected_rectangles=reference.rectangles(ref, other))
