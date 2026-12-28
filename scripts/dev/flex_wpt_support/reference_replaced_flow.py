"""Independently sized, adjacent inline controls and one text anchor."""
from math import floor, isfinite

from .reference_strips_source import length


def control(host, test):
    s = host["style"]
    vertical = s.get("float") == "left"
    if (s.keys() - {"width", "height", "margin-bottom", "margin-right", "line-height", "background", "float", "clear"}
            or s.get("clear") not in (None, "all")
            or any(s.get(k) != test["style"].get(k) for k in ("background", "margin-bottom", "margin-right", "float"))
            or s.get("line-height") != ("0" if vertical else "8px")):
        raise ValueError("unsupported replaced control")
    width = length(s["width"])
    x = y = row_height = 0
    items = host["children"]
    text = host.get("text")
    if vertical and "text" in items[0]:
        start, *items = items
        text = start["text"]
        if (start["style"].keys() != {"height", "font"} or start["children"]
                or start["style"]["font"] != test["style"]["font"]):
            raise ValueError("unexpected reference text anchor")
        y = length(start["style"]["height"])
    if test.get("text") != text:
        raise ValueError("different anonymous text")
    # The control uses a spacer or a line box instead of a flex item. Its
    # text has the same origin, but the anonymous border size is unobservable.
    frames = [[0, 0, None, None]] if text else []
    for i, (node, subject) in enumerate(zip(items, test["children"], strict=True)):
        t = node["style"]
        floated = node["asset"] == "fieldset" and not vertical
        expected = "right" if text and not vertical else "left" if floated else None
        if (node["asset"] != subject["asset"] or node["children"] or t["border"] != subject["style"]["border"]
                or t.keys() - {"width", "height", "border", "float", "padding", "margin", "background", "border-radius"}
                or any(t.get(k, "0") != "0" for k in ("padding", "margin", "border-radius"))
                or t.get("background") != subject["style"].get("background") or t.get("float") != expected):
            raise ValueError("different reference asset, border or float")
        edge = length(t["border"].split()[0])
        w, h = length(t["width"]) + 2 * edge, length(t["height"]) + 2 * edge
        if vertical:
            if w != width:
                raise ValueError("reference leaf does not fill its column")
        elif text:
            if len(items) != 1 or h != length(s["height"]):
                raise ValueError("unexpected right float")
            x = width - w
        elif i and ((not floated and node["separator"]) or row_height != h):
            raise ValueError("unsupported reference inline gap or height")
        if x + w > width:
            raise ValueError("unexpected reference wrapping")
        frames.append([x, y, w, h])
        row_height = h
        if vertical:
            y += h
        else:
            x += w
    return [[0, 0, width, length(s["height"]) if "height" in s else row_height], *frames]


def _edges(rect):
    x, y, w, h = rect
    if not all(map(isfinite, rect)) or min(w, h) <= 0:
        raise ValueError("invalid replaced geometry")
    return [floor(n + .5) for n in (x, y, x + w, y + h)]


def compare(case, results):
    # The vertical fixed references use one-decimal lengths. A 1x raster
    # snaps shared edges, not each item's width/height separately.
    for group, check in zip(results, case["expected"], strict=True):
        for actual, target in zip(group, check, strict=True):
            edges = _edges(actual)
            if target[2:] == [None, None]:
                if actual[:2] == target[:2]:
                    continue
            elif edges == _edges(target):
                continue
            return dict(status="failed", actual=results)
    return dict(status="passed", actual=results)
