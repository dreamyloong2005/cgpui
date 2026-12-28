"""Ahem controls: physical rectangles for floats or separated block stacks."""
from .position_style import dimensions, edges, px


def _placement(host):
    s = host["style"]
    items = host["children"]
    if s["display"] == "flex":
        # Sideways controls are ordinary horizontal-tb, unwrapped columns.
        # The fixed words below must fit without any free-space negotiation.
        if (s.get("writing-mode") or s["flex-flow"] not in ("column", "column-reverse")
                or s["align-items"] not in ("start", "end")):
            raise ValueError("unexpected sideways control")
        return items, True, s["flex-flow"] == "column-reverse", s["align-items"] == "end"
    mode = s["writing-mode"]
    horizontal = mode == "horizontal-tb"
    if s["display"] != "block" or mode not in ("horizontal-tb", "vertical-lr", "vertical-rl"):
        raise ValueError("unexpected control writing mode")
    if "float" in items[0]["style"]:
        side, = {item["style"]["float"] for item in items}
        if side not in ("left", "right"):
            raise ValueError("unknown control float")
        return items, not horizontal, side == "right", mode == "vertical-rl"
    for _, separator in zip(items[::2], items[1::2], strict=True):
        if (separator["tag"] != "nocollapse" or separator["children"] or separator.get("text") or
                any(separator["style"][k] != v for k, v in
                    (("display", "block"), ("overflow", "hidden"), ("height", "0")))):
            raise ValueError("missing margin-collapse separator")
    return items[::2], horizontal, mode == "vertical-rl", s["direction"] == "rtl"


def _size(item):
    s = item["style"]
    inline = px(s["inline-size"])
    font, family = s["font"].split()
    words = item["text"].split()
    if family != "Ahem" or not words or not 0 < inline < px(font) or any(len(w) != 1 for w in words):
        raise ValueError("expected one oversized Ahem letter per line")
    horizontal = s["writing-mode"] == "horizontal-tb"
    axis = "height" if horizontal else "width"
    block = px(s[axis]) if axis in s else len(words) * px(font)
    if s["border"] != "2px solid black" or ("width" if horizontal else "height") in s:
        raise ValueError("unsupported Ahem item edge")
    width, height = (inline, block) if horizontal else (block, inline)
    return [width + 4, height + 4]


def reference(host):
    box, _ = dimensions(host["style"])
    w, h = box["width"], box["height"]
    left = box["border_left"] + box["padding_left"]
    top = box["border_top"] + box["padding_top"]
    items, vertical, reverse, far = _placement(host)
    result = [[0, 0, left + w + box["border_right"] + box["padding_right"],
               top + h + box["border_bottom"] + box["padding_bottom"]]]
    limit, cross = (h, w) if vertical else (w, h)
    cursor = 0
    for item in items:
        width, height = _size(item)
        mt, mr, mb, ml = edges(item["style"], "margin").values()
        main, other = (height, width) if vertical else (width, height)
        a, b, c, d = (mt, mb, ml, mr) if vertical else (ml, mr, mt, mb)
        p = limit - cursor - b - main if reverse else cursor + a
        q = cross - d - other if far else c
        x, y = (q, p) if vertical else (p, q)
        cursor += a + main + b
        if cursor > limit or c + other + d > cross:
            raise ValueError("fixed Ahem controls do not fit")
        result.append([left + x, top + y, width, height])
    return items, result
