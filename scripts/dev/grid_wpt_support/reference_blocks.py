"""Simple fixed-size, non-Grid paint references from the WPT match file."""
import re

from . import reference

LEAF = {"display", "selected", "width", "height", "background-color"}


def percentage_row(nodes, styles, flush):
    """One line of empty floats directly in the document's content box."""
    first = 0
    if nodes[0]["tag"] == "p":
        from .reftest_header import caption
        _, first = caption(nodes, styles)
    room = 800 if flush else 784
    rects, left = [], 0
    for node, s in zip(nodes[first:], styles[first:], strict=True):
        if (node["tag"] != "div" or node["parent"] != -1 or node["text"].strip(reference.SPACE)
                or "image" in node or s.get("float") != "left" or
                s.keys() - {"width", "min-height", "background-color", "selected", "float"} or
                not re.fullmatch(r"\d+%", s.get("width", ""))):
            raise ValueError("unsupported top-level float reference")
        width = room * int(s["width"][:-1]) / 100
        height = reference.length(s.get("min-height", ""))
        if width <= 0 or height <= 0 or left + width > room or not width.is_integer():
            raise ValueError("wrapping or fractional reference floats")
        rects.extend(reference.frame(s, left, 0, width, height, [0]*4))
        left += width
    if not rects:
        raise ValueError("empty float reference")
    return rects


def _size(s):
    w, h = (reference.length(s.get(k, "0px")) for k in ("width", "height"))
    if min(w, h) <= 0 or s.get("display", "block") != "block":
        raise ValueError("expected a fixed reference block")
    return w, h


def _leaves(nodes, styles, children, i, optional):
    if nodes[i]["text"].strip(reference.SPACE):
        raise ValueError("mixed reference text")
    for k in children[i]:
        s, node = styles[k], nodes[k]
        if (s.keys() - LEAF - optional or children[k] or node["tag"] != "div" or
                node["text"].strip(reference.SPACE) or "image" in node):
            raise ValueError("expected a plain reference block")
        yield s, *_size(s)


def flex(nodes, styles, children, i, x, y):
    # Two non-flexing boxes, a definite main size, no margins, no gap.
    # With positive free space the pair touches the two opposite edges.
    s = styles[i]
    if (nodes[i]["tag"] != "div" or s.keys() - LEAF - {"flex-direction", "justify-content"}
            or s.get("justify-content") != "space-between" or len(children[i]) != 2
            or s.get("flex-direction", "row") not in ("row", "column")):
        raise ValueError("unsupported flex reference")
    w, h = _size(dict(s, display="block"))
    a, b = _leaves(nodes, styles, children, i, set())
    horizontal = s.get("flex-direction", "row") == "row"
    dx, dy = (w-b[1], 0) if horizontal else (0, h-b[2])
    if (dx < a[1] if horizontal else dy < a[2]):
        raise ValueError("shrinking reference flex items")
    rects = reference.frame(s, x, y, w, h, [0]*4)
    rects.extend(reference.frame(a[0], x, y, a[1], a[2], [0]*4))
    rects.extend(reference.frame(b[0], x+dx, y+dy, b[1], b[2], [0]*4))
    return rects, [], h


def fixed(nodes, styles, children, i, x, y, width, top):
    # No sibling margin pairs, no wrapping or overlapping floats. Top
    # padding or border must prevent parent/first-child collapse.
    if width is None:
        raise ValueError("indefinite reference line width")
    painted, floats = [], []
    offset = height = 0
    optional = {"margin-left", "margin-top", "float"}
    for s, w, h in _leaves(nodes, styles, children, i, optional):
        if "float" in s:
            if (s["float"] != "left" or height or offset+w > width or
                    s.keys() & {"margin-left", "margin-top"}):
                raise ValueError("wrapping or margined reference float")
            floats.extend(reference.frame(s, x+offset, y, w, h, [0]*4))
            offset += w
            continue
        m = s.get("margin-left", "0px")
        left = max(0, width-w) if m == "auto" else reference.length(m)
        gap = reference.length(s.get("margin-top", "0px"))
        if gap < 0 or gap and not top and not height:
            raise ValueError("possible reference margin collapse")
        height += gap
        if any(r[1]+r[3] > y+height for r in floats):
            raise ValueError("overlapping reference float")
        painted.extend(reference.frame(s, x+left, y+height, w, h, [0]*4))
        height += h
    return painted + floats, height
