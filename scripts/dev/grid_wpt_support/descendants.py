"""Reduce simple block content to intrinsic metrics, never used Grid geometry.

The native test adapter lays out the grid item itself. Descendant coordinates
are not synthesized: checks on those nodes still need a separate layout host.
"""
import re

from . import boxes


def _check(style):
    if any(k in style for k in ("column-count", "column-width", "float", "::before",
                                "::after", "transform", "zoom", "aspect-ratio",
                                "white-space", "vertical-align", "text-orientation")):
        raise ValueError("unsupported descendant formatting context")


def _empty(style, axis):
    """Outer contribution of a leaf with no content or line boxes."""
    edges = sum(boxes.px(style.get(k, "0px")) for side in boxes.SIDES[axis]
                for k in ("padding-" + side, "border-" + side + "-width"))
    border_box = style.get("box-sizing") == "border-box"
    value = style.get(axis, "0px")
    # An empty block with a cyclic percentage contributes only its edges
    # to intrinsic sizing. This says nothing about its final used size.
    if re.fullmatch(r"\d+(?:\.\d+)?%", value):
        value = "0px"
    minimum = boxes.px(style.get("min-" + axis, "0px"))
    maximum = boxes.px(style["max-" + axis]) if "max-" + axis in style else float("inf")
    size = max(minimum, min(maximum, boxes.px(value)))
    return max(edges, size) if border_box else size + edges


def _line(style, inline, block):
    # Each hard line holds one empty baseline-aligned inline-block.
    # Its alphabetic baseline is the bottom edge; vertical text uses
    # the central baseline. Ahem has 0.8em ascent and 0.2em descent.
    if "line-height" not in style:
        raise ValueError("unknown inline strut")
    height = boxes.px(style["line-height"])
    if not height:
        return inline, block, block / 2 if "writing-mode" in style else block
    if style.get("font-family", "").lower() != "ahem" or "writing-mode" in style:
        raise ValueError("unsupported inline strut metrics")
    ascent = height / 2 + .3 * boxes.px(style.get("font-size", "16px"))
    baseline = max(ascent, block)
    return inline, baseline + max(0, height - ascent), baseline


def _clamp(style):
    value = style.get("-webkit-line-clamp") or style.get("line-clamp")
    if value is None:
        return None
    if not re.fullmatch(r"[1-9]\d*(?: no-ellipsis)?", value):
        raise ValueError("unsupported line clamp")
    return int(value.split()[0])


def _baselines(style, result, first, last):
    # CSS Align §9.1 clamps a scroll container's baselines to its border
    # edges. Native coordinates include padding and margins separately.
    horizontal = "writing-mode" not in style
    axis = "height" if horizontal else "width"
    start, end = boxes.SIDES[axis]
    box = boxes.dimensions(style)
    extent = box.get(axis, result["line_height"])
    key = "baseline_y" if horizontal else "baseline_x"
    for name, value in ((key, first), ("last_" + key, last)):
        if style.get("writing-mode") == "vertical-rl":
            value = extent - value
        if style.get("overflow-" + key[-1]) == "hidden":
            value = max(-box.get("padding_" + start, 0),
                        min(value, extent + box.get("padding_" + end, 0)))
        result[name] = value


def _lines(n, nodes, styles, children, items, depth=0):
    """Flatten only hard lines. Plain block wrappers create a line boundary."""
    style = styles[n]
    mode = style.get("writing-mode")
    inline, block = ("height", "width") if mode else ("width", "height")
    start = "margin-" + {None: "top", "vertical-lr": "left", "vertical-rl": "right"}[mode]
    if nodes[n]["text"].replace("\0", "").strip():
        raise ValueError("mixed descendant text")
    lines = []
    previous = None
    margin = 0
    for i in items:
        s = styles[i]
        if "image" in nodes[i] or "content" in s:
            raise ValueError("replaced non-grid descendant")
        _check(s)
        if nodes[i]["tag"] == "br":
            if previous != "inline-block":
                raise ValueError("empty descendant line")
            previous = "br"
            continue
        display = s.get("display", "block")
        if (display not in ("block", "inline-block", "inline") or "position" in s or
                s.get("writing-mode") != mode or _clamp(s) or
                any(k.startswith("margin-") and k != start for k in s)):
            raise ValueError("unsupported descendant display or positioning")
        if previous == "inline-block" and display != "block":
            raise ValueError("wrapping inline-block siblings")
        previous = display
        if children.get(i):
            if (depth >= 4 or display == "inline-block" or
                    (display == "inline" and i != items[-1]) or
                    any(k.startswith(("padding-", "border-", "width", "height",
                                      "min-", "max-", "overflow-")) for k in s)):
                raise ValueError("decorated descendant wrapper")
            if start in s:
                if depth or len(items) != 1 or display != "block":
                    raise ValueError("collapsing descendant margins")
                margin = boxes.px(s[start])
            nested, _ = _lines(i, nodes, styles, children, children[i], depth + 1)
            lines.extend(nested)
            continue
        if nodes[i]["text"].strip() or start in s or display == "inline":
            raise ValueError("nonempty or margined descendant")
        w, h = _empty(s, inline), _empty(s, block)
        lines.append(_line(style, w, h) if display == "inline-block" else (w, h, None))
    if (previous == "br" and style.get("line-height") != "0px") or not lines:
        raise ValueError("incomplete descendant lines")
    return lines, margin


def content(n: int, nodes: list[dict], styles: list[dict], children: dict[int, list[int]]) -> dict:
    if any("image" in nodes[i] for i in children.get(n, ())):
        from .inline_image import content as inline_image
        return inline_image(n, nodes, styles, children)
    style = styles[n]
    _check(style)
    mode = style.get("writing-mode")
    if mode not in (None, "vertical-lr", "vertical-rl"):
        raise ValueError("unsupported descendant writing mode")
    items = [i for i in children.get(n, ()) if styles[i].get("position") != "absolute"
             and styles[i].get("display") != "none"]
    if not any(nodes[i]["tag"] != "br" for i in items):
        text = nodes[n]["text"]
        return boxes.text_run(text, style) if text.strip() else {}
    lines, margin = _lines(n, nodes, styles, children, items)
    clamp = _clamp(style)
    has_baselines = [b is not None for _, _, b in lines]
    if not all(has_baselines) and (clamp or any(has_baselines)):
        raise ValueError("mixed block and line content")
    lines = lines[:clamp]
    width = max(w for w, _, _ in lines)
    height = sum(h for _, h, _ in lines) + margin
    result = dict(min_content=width, max_content=width, line_height=max(0, height), vertical=bool(mode))
    if all(has_baselines):
        _baselines(style, result, margin + lines[0][2], height - lines[-1][1] + lines[-1][2])
    return result
