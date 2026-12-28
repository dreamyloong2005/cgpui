"""Reference-only two-item block, float and fixed-line flow on either axis."""
import re

from .position_style import PALETTE, edges, px


def _size(raw, parent):
    if match := re.fullmatch(r"(\d+)%", raw):
        return parent * int(match[1]) / 100
    if match := re.fullmatch(r"calc\(100% - (\d+px)\)", raw):
        return parent - px(match[1])
    return px(raw)


def _space(remaining, mode):
    if mode is None:
        return 0
    if remaining < 0 or mode != "space-around":
        raise ValueError("unknown or overflowing spacing")
    return remaining / 4


def frames(panel, left, top):
    s = panel["style"]
    a, b = [node["style"] for node in panel["children"]]
    if s.get("display") not in (None, "flex") or s.get("flex-direction") not in (None, "column"):
        raise ValueError("unsupported reference flow")
    horizontal = s.get("float") == "left"
    main, cross, end = ("width", "height", "bottom") if horizontal else ("height", "width", "right")
    length, span = px(s[main]), px(s[cross])
    w, h = (length, span) if horizontal else (span, length)
    yield [left, top, w, h, PALETTE[s["background"]]]
    widths, heights, borders = [], [], []
    for cell in (a, b):
        if (cell.keys() - {"width", "height", "border", "border-width", "background", "display",
                           "float", "flex", "margin-right", "margin-bottom"} or
                cell.get("border") not in (None, "solid coral")):
            raise ValueError("unrecognized overflow reference")
        edge = edges({"border": cell.get("border-width", "0")}, "border")
        x, y = edge["border_left"], edge["border_top"]
        if edge["border_right"] != x or edge["border_bottom"] != y:
            raise ValueError("asymmetric reference edges")
        m, c = (x, y) if horizontal else (y, x)
        widths.append(_size(cell[main], length) + m * 2 if main in cell else None)
        heights.append(_size(cell.get(cross, "100%"), span) + c * 2 - px(cell.get("margin-" + end, "0")))
        borders.append((m, c))
    if widths == [None, None]:
        free = length - sum(m * 2 for m, _ in borders)
        factors = [int(item["flex"]) for item in (a, b)]
        widths = [free * n / sum(factors) + m * 2 for n, (m, _) in zip(factors, borders)]
    if s.get("flex-wrap") == "wrap":
        if sum(widths) <= length:
            raise ValueError("requires two reference lines")
        gap = _space(span - sum(heights), s.get("align-content"))
        starts, tops = [0, 0], [gap, heights[0] + gap * 3]
    else:
        gap = _space(length - sum(widths), s.get("justify-content"))
        starts = [gap, widths[0] + gap * 3]
        tops = [(span - h) / 2 if s.get("align-items") == "center" else 0 for h in heights]
    for cell, x, y, u, v, (m, c) in zip((a, b), starts, tops, widths, heights, borders, strict=True):
        if s.get("overflow") in ("hidden", "auto", "scroll"):
            if m or c:
                raise ValueError("unsupported reference border clipping")
            u, v = min(u, length - x), min(v, span - y)
        for edge in ([True, False] if m or c else [False]):
            i, j = (0, 0) if edge else (m, c)
            l, t, r, d = x + i, y + j, u - i * 2, v - j * 2
            if not horizontal:
                l, t, r, d = t, l, d, r
            yield [left + l, top + t, r, d, 0xff7f50 if edge else PALETTE[cell["background"]]]
