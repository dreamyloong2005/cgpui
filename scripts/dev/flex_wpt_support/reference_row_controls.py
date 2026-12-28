"""Explicit reference anchors, block flow, equal-height floats and inline rows."""
from .position_style import edges, px


def _anchors(items, width, height):
    for item in items:
        s, w, h, mt, mr, mb, ml = item
        if s.get("position") != "absolute" or "left" not in s:
            raise ValueError("reference item missing absolute anchor")
        if s.get("bottom", "auto") != "auto":
            if s.get("top", "auto") != "auto":
                raise ValueError("conflicting reference insets")
            top = height - px(s["bottom"]) - mb - h
        else:
            top = px(s.get("top", "0")) + mt
        yield [px(s["left"]) + ml, top, w, h]


def _reverse(items, width, height, style):
    if style.get("flex-direction") != "row-reverse" or style.get("justify-content") not in (
            "flex-start", "flex-end") or style.get("direction", "ltr") not in ("ltr", "rtl"):
        raise ValueError("expected only reversed fixed-size reference strip")
    if any(s.get("flex") != "none" or s.get("display") != "inline-grid" or
           s.get("place-items") != "center" for s, *_ in items):
        raise ValueError("unsupported reference shrink or alignment")
    used = sum(w + mr + ml for s, w, h, mt, mr, mb, ml in items)
    if used > width:
        raise ValueError("reference items do not fit")
    rtl = style.get("direction") == "rtl"
    x = 0 if rtl == (style["justify-content"] == "flex-start") else width - used
    placed = []
    for s, w, h, mt, mr, mb, ml in (items if rtl else reversed(items)):
        placed.append([x + ml, mt, w, h])
        x += w + ml + mr
    return placed if rtl else placed[::-1]


def _item(s, limit, probes):
    if s.keys() - {"width", "height", "background", "float", "position", "top", "bottom", "left", "margin",
                   "margin-left", "margin-top", "margin-bottom", "max-width", "padding", "display", "font-family",
                   "text-align", "color",
                   "place-items", "flex", "probe"}:
        raise ValueError("unexpected reference item property")
    _, _, tw, th = probes[s["probe"]] if "probe" in s else (0, 0, 0, 0)
    pad = edges(s, "padding")
    if s.get("width", "").endswith("%"):
        w = limit * int(s["width"][:-1]) / 100
    else:
        w = px(s["width"]) if "width" in s else tw
    h = px(s["height"]) if "height" in s else th
    if "max-width" in s:
        w = min(w, px(s["max-width"]))
    w += pad["padding_left"] + pad["padding_right"]
    h += pad["padding_top"] + pad["padding_bottom"]
    m = edges(s, "margin", auto=True)
    if m["margin_left"] == m["margin_right"] == "auto" and s.get("display") == "block":
        m["margin_left"] = m["margin_right"] = (limit - w) / 2
    if "auto" in m.values() or min(w, h) <= 0:
        raise ValueError("invalid control box")
    return s, w, h, *m.values()


def _flow(items, limit, nowrap):
    x = y = tallest = 0
    flow, = {(s.get("display"), s.get("float")) for s, *_ in items}
    block, floating = flow == ("block", None), flow[1] in ("left", "right")
    if not (block or floating or flow == ("inline-block", None)):
        raise ValueError("unmodeled row flow")
    for s, w, h, mt, mr, mb, ml in items:
        if s.keys() & {"position", "top", "bottom", "left", "place-items", "flex"}:
            raise ValueError("unexpected reference positioning")
        advance, outer = w + ml + mr, h + mt + mb
        if x and (block or (not nowrap and x + advance > limit)):
            if not floating and not block:
                raise ValueError("unexpected wrapping inline reference")
            x, y, tallest = 0, y + tallest, 0
        if not block and tallest and tallest != outer:
            raise ValueError("uneven reference row heights")
        if block and len(items) > 1 and (mt or mb):
            raise ValueError("potential block margin collapse")
        left = limit - x - w - mr if flow[1] == "right" else x + ml
        yield [left, y + mt, w, h]
        x += advance
        tallest = max(outer, tallest)


def frames(plan, probes):
    s = plan["style"]
    edge = int("border" in s)
    width = px(s["width"])
    height = px(s["height"]) if "height" in s else None
    items = [_item(t, width, probes) for t in plan["items"]]
    top = edges(s, "padding")["padding_top"]
    if s.get("position") == "relative":
        rects = list(_anchors(items, width, height))
    elif s.get("display") == "flex":
        rects = _reverse(items, width, height, s)
    else:
        rects = list(_flow(items, width, s.get("white-space") == "nowrap"))
    if height is None:
        height = max(r[1] + r[3] + item[5] for r, item in zip(rects, items, strict=True))
    return [[0, 0, width + 2 * edge, height + top + 2 * edge],
            *[[x + edge, y + edge + top, w, h] for x, y, w, h in (rects[i] for i in plan["order"])]]
