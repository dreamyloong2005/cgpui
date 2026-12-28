"""Independent XHTML controls: fixed inline rows or vertical block stacks."""
from .reference_strips_source import geometry, length


def _extent(box, axis, start, end, default=None):
    offset = box.get("border_" + start, 0) + box["padding_" + start]
    tail = box.get("border_" + end, 0) + box["padding_" + end]
    return offset, offset + tail + box.get(axis, default)


def _collapse(a, b):
    return max(a, b, 0) + min(a, b, 0)


def _place(host, vertical):
    x = y = last = 0
    for i, item in enumerate(host["children"]):
        s = item["style"]
        if vertical:
            if "display" in s:
                raise ValueError("expected ordinary block controls")
        elif s.get("display") != "inline-block" or (i and item["separator"]):
            raise ValueError("expected contiguous inline controls")
        extra = None
        if item["children"]:
            prop = "margin-top" if vertical else "margin-left"
            if s.keys() - {prop, "display", "vertical-align"} or prop not in s:
                raise ValueError("unexpected reference margin wrapper")
            extra = length(s[prop])
            item, = item["children"]
        box, visual, m = geometry(item, control=True)
        if extra is not None:
            if vertical:
                m["margin_top"] = _collapse(m["margin_top"], extra)
            else:
                m["margin_left"] += extra
        _, w = _extent(box, "width", "left", "right")
        _, h = _extent(box, "height", "top", "bottom")
        left = x + m["margin_left"]
        top = y + _collapse(last, m["margin_top"])
        right, bottom = left + w + m["margin_right"], top + h + m["margin_bottom"]
        if vertical:
            y, last = top + h, m["margin_bottom"]
        else:
            x = right
        yield visual, [left, top, w, h], right, bottom


def control(host, keys, shift, vertical, test_margins):
    box, appearance, margins = geometry(host, control=True, root=True)
    if host["style"].get("display") or vertical != (host["style"].get("float") == "left"):
        raise ValueError("unexpected control host")
    tiles = list(_place(host, vertical))
    dx, width = _extent(box, "width", "left", "right", max(p[2] for p in tiles))
    dy, height = _extent(box, "height", "top", "bottom", max(p[3] for p in tiles))
    if len(tiles) != len(keys) or (not vertical and "width" in box and tiles[-1][2] > box["width"] + 1e-6):
        raise ValueError("reference row wraps or omits items")
    # An unpainted strip's main size may deliberately differ: the WPT uses
    # wider/taller controls to position overflowing subjects with margins.
    if not any(appearance):
        axis = int(vertical)
        main = "margin_top" if vertical else "margin_left"
        shift = shift.copy()
        displaced = shift[axis] or margins[main] != test_margins[main]
        shift[axis] += margins[main] - test_margins[main]
        margins[main] = test_margins[main]
        if vertical and ("height" not in box or displaced):
            height = None
        elif not vertical and "width" not in box:
            width = None
    frames = [[0, 0, width, height]]
    # Retain the actual control order and paint before matching source-order
    # geometry (the reversed cases intentionally order children differently).
    layers = [([0, 0, width, height], appearance)] if any(appearance) else []
    layers.extend(([x + dx + shift[0], y + dy + shift[1], w, h], visual)
                  for visual, (x, y, w, h), _, _ in tiles)
    for key in keys:
        i = next((i for i, row in enumerate(tiles) if row[0] == key), None)
        if i is None:
            raise ValueError("no control item with the required paint identity")
        _, (x, y, w, h), _, _ = tiles.pop(i)
        frames.append([x + dx + shift[0], y + dy + shift[1], w, h])
    return frames, appearance, margins, layers
