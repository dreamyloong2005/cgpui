"""Paint a deliberately small set of inert non-grid WPT reference diagrams.

Coordinates are local to the first content after the explanatory paragraphs.
No browser measurements, layout engine, scripts or fixture filenames are used.
"""
from collections import defaultdict
import math
import re

from .boxes import px

SIDES = ("top", "right", "bottom", "left")
TEXT = {"font-size", "font-family", "line-height", "color", "selected", "display"}
BORDER = {f"border-{side}-{prop}" for side in SIDES for prop in ("color", "style", "width")}
BLOCK = TEXT | BORDER | {"width", "height", "position", "left", "top", "background-color",
                         "box-sizing", "margin-bottom"} | {"padding-" + side for side in SIDES}
SPACE = " \n\r\t\f"


def length(value):
    n = px(value)
    if not math.isfinite(n):
        raise ValueError("nonfinite reference length")
    return n


def color(value):
    if value in ("transparent", "rgba(0, 0, 0, 0)"):
        return None
    match = re.fullmatch(r"rgb\((\d{1,3}), *(\d{1,3}), *(\d{1,3})\)", value)
    if not match or max(map(int, match.groups())) > 255:
        raise ValueError("reference requires an opaque RGB color")
    return list(map(int, match.groups()))


def frame(style, x, y, w, h, border):
    rects = []
    ink = color(style.get("background-color", "transparent"))
    if ink and w and h:
        rects.append([x, y, w, h, *ink])
    t, r, b, l = border
    edges = ((x, y, w, t), (x+w-r, y+t, r, h-t-b),
             (x, y+h-b, w, b), (x, y+t, l, h-t-b))
    previous = None
    for side, size, rect in zip(SIDES, border, edges, strict=True):
        if not size:
            continue
        prefix = "border-" + side
        paint = color(style.get(prefix + "-color", style.get("color", "rgb(0, 0, 0)")))
        if (style.get(prefix + "-style") != "solid" or paint is None or
                (previous and paint != previous)):
            raise ValueError("unsupported reference border joins")
        previous = paint
        if rect[2] and rect[3]:
            rects.append([*rect, *paint])
    return rects


def squares(nodes, styles, root, children, x, y, width):
    # Ahem's ASCII capitals fill their em square. Unit line height
    # and explicit breaks let us model the diagram without text shaping.
    parent = nodes[root]
    text = parent["text"]
    offsets = parent.get("offsets", [])
    if text.strip(SPACE + "\0") or len(offsets) != len(children):
        raise ValueError("unknown reference inline spacing")
    size = length(styles[root].get("font-size", "16px"))
    line = styles[root].get("line-height")
    if size <= 0 or not line or length(line) != size:
        raise ValueError("unsupported reference inline metrics")
    rects = []
    col = row = 0
    for j, i in enumerate(children):
        node, style = nodes[i], styles[i]
        if (style.keys() - TEXT - {k for k in BORDER if k.endswith("-color")} or
                style.get("display") != "inline" or
                style.get("font-family", "").lower() != "ahem" or
                length(style.get("font-size", "16px")) != size or style.get("line-height") != line):
            raise ValueError("unsupported reference inline style")
        if node["tag"] == "br" and col:
            row += 1
            col = 0
            continue
        if node["tag"] != "span" or not re.fullmatch(r"[A-Z]", node["text"]):
            raise ValueError("unsupported reference text")
        if col and offsets[j] != offsets[j-1]:
            raise ValueError("space between reference glyphs")
        ink = color(style.get("color", "rgb(0, 0, 0)"))
        if not ink or (width is not None and (col+1)*size > width):
            raise ValueError("unsupported reference line")
        rects.append([x+col*size, y+row*size, size, size, *ink])
        col += 1
    if not col:
        raise ValueError("empty final reference line")
    return rects, (row+1)*size


def rectangles(nodes: list[dict], styles: list[dict], *, flush=False) -> list[list[float]]:
    if any(n["parent"] == -1 and s.get("float") == "left" and s.get("width", "").endswith("%")
           for n, s in zip(nodes, styles, strict=True)):
        from .reference_blocks import percentage_row
        return percentage_row(nodes, styles, flush)

    children = defaultdict(list)
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        parent = node["parent"]
        if not -1 <= parent < i:
            raise ValueError("invalid reference tree")
        if style.get("display") != "none":
            children[parent].append(i)

    def paint(i, x, y, room, depth):
        node, s, kids = nodes[i], styles[i], children[i]
        if s.get("display") == "flex" and not depth:
            from . import reference_blocks
            return reference_blocks.flex(nodes, styles, children, i, x, y)
        if s.get("position") == "absolute" and {"left", "top", "width", "height"} <= s.keys():
            # Definite LTR, top-to-bottom overconstraints ignore right and bottom.
            s = {k: v for k, v in s.items() if k not in ("right", "bottom")}
        if (depth > 24 or node["tag"] != "div" or s.keys() - BLOCK or
                s.get("display", "block") != "block"):
            raise ValueError("unsupported reference formatting context")
        position = s.get("position", "static")
        if position not in ("static", "relative", "absolute"):
            raise ValueError("unsupported reference positioning")
        if position != "static":
            x += length(s.get("left", "0px"))
            y += length(s.get("top", "0px"))
        border = [length(s.get(f"border-{d}-width", "0px")) for d in SIDES]
        top, right, bottom, left = [b + length(s.get("padding-" + d, "0px"))
                                    for b, d in zip(border, SIDES, strict=True)]
        border_box = s.get("box-sizing", "content-box") == "border-box"
        width = None if room is None else max(0, room - left - right)
        if "width" in s:
            width = max(0, length(s["width"]) - (left + right if border_box else 0))
        positioned = []
        if any(nodes[k]["tag"] != "div" for k in kids):
            if any(children[k] for k in kids):
                raise ValueError("nested reference inline content")
            inner, height = squares(nodes, styles, i, kids, x+left, y+top, width)
        elif node["text"].strip(SPACE) and not kids:
            from . import ahem_reference
            inner, height = ahem_reference.runs(node["text"], s, x+left, y+top, width)
        elif any(styles[k].keys() & {"margin-left", "margin-top", "float"} for k in kids):
            from . import reference_blocks
            inner, height = reference_blocks.fixed(nodes, styles, children, i, x+left, y+top, width, top)
        else:
            if node["text"].strip(SPACE):
                raise ValueError("unsupported reference text")
            inner, height = [], 0
            for k in kids:
                child = styles[k]
                if child.get("position") == "absolute":
                    if position == "static" or not {"left", "top", "width"} <= child.keys():
                        raise ValueError("unknown reference containing block or static position")
                    _, layers, _ = paint(k, x+border[3], y+border[0], None, depth+1)
                else:
                    blocks, layers, dy = paint(k, x+left, y+top+height, width, depth+1)
                    inner.extend(blocks)
                    height += dy
                positioned.extend(layers)
        if "height" in s:
            height = max(0, length(s["height"]) - (top + bottom if border_box else 0))
        height += top + bottom
        if width is None and (any(border) or color(s.get("background-color", "transparent"))):
            raise ValueError("unknown reference paint width")
        if depth and "margin-bottom" in s:
            raise ValueError("possibly collapsing reference margin")
        blocks = frame(s, x, y, (width or 0)+left+right, height, border) + inner
        # CSS 2 Appendix E: ordinary in-flow blocks precede positioned
        # descendants with auto z-index, even siblings later in the DOM.
        if position != "static":
            blocks, positioned = [], blocks + positioned
        return blocks, positioned, height + length(s.get("margin-bottom", "0px"))

    result, overlays = [], []
    cursor = 0
    started = False
    for i in children[-1]:
        if not started and nodes[i]["tag"] == "p":
            continue
        started = True
        if styles[i].get("position") == "absolute":
            raise ValueError("viewport-positioned reference")
        layers, positioned, dy = paint(i, 0, cursor, None, 0)
        result.extend(layers)
        overlays.extend(positioned)
        cursor += dy
    result.extend(overlays)
    if not result:
        raise ValueError("empty reference")
    return result
