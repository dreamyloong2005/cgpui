"""Ahem line-box contributions of a single inline replaced image."""
from . import boxes

_FONT = {"font-family", "font-size", "line-height", "writing-mode", "text-orientation"}
_PAINT = {"color", "background-color", "selected"}


def inert_canvas(n, nodes, styles, children):
    """One undecorated transparent inline canvas with a zero-height strut."""
    indices, host = children[n], styles[n]
    if len(indices) != 1 or nodes[indices[0]]["tag"] != "canvas":
        return None
    i, = indices
    leaf = styles[i]
    asset = nodes[i].get("image", {})
    metrics = {"selected", "line-height", "font-size", "font-family"}
    if (not asset.get("image_canvas") or children.get(i) or
            any(nodes[k]["text"].strip(" \n\t\r\f") or styles[k].get("line-height") != "0px"
                for k in (n, i)) or
            host.keys() - metrics - {"background-color", "min-height"} or
            leaf.keys() - metrics - {"display", "aspect-ratio", "overflow-x", "overflow-y"} or
            leaf.get("display") != "inline" or
            "aspect-ratio" in leaf and not leaf["aspect-ratio"].startswith("auto ") or
            any(leaf.get("overflow-" + d, "clip") != "clip" for d in "xy")):
        return None
    w, h = asset["image_width"], asset["image_height"]
    if h < boxes.px(host.get("font-size", "16px")):
        return None
    return dict(min_content=w, max_content=w, line_height=h, baseline_y=h, last_baseline_y=h)


def content(n, nodes, styles, children):
    if metrics := inert_canvas(n, nodes, styles, children):
        return metrics
    style = styles[n]
    mode = style.get("writing-mode")
    indices = children[n]
    # These constrain the outer item, not its fixed-size line contents.
    # boxes.dimensions() has already forwarded explicit zeros to Grid.
    zero = {k for k in ("min-width", "min-height") if style.get(k) == "0px"}
    if (mode not in (None, "vertical-rl", "vertical-lr") or
            style.get("text-orientation", "mixed") not in ("mixed", "sideways") or
            style.get("font-family", "").lower() != "ahem" or
            style.keys() - _FONT - _PAINT - zero - (boxes.ITEM - {"aspect-ratio"}) or
            [nodes[i]["tag"] for i in indices] not in (["img"], ["br", "img"]) or
            nodes[n]["text"].strip() != ("\0" if len(indices) == 2 else "")):
        raise ValueError("unsupported inline image or strut")
    block = "width" if mode else "height"
    for i in indices:
        current = styles[i]
        allowed = _FONT | _PAINT | {"display"}
        if nodes[i]["tag"] == "img":
            allowed |= {block, "overflow-x", "overflow-y", "vertical-align"}
        if (current.get("display") != "inline" or current.keys() - allowed or
                any(style.get(k) != current.get(k) for k in _FONT) or
                children.get(i) or nodes[i]["text"].strip()):
            raise ValueError("unexpected inline image formatting")
    image = nodes[indices[-1]].get("image", {})
    child = styles[indices[-1]]
    if (not image or child.get("vertical-align", "baseline") not in ("baseline", "middle") or
            any(child.get("overflow-" + k, "clip") != "clip" for k in "xy")):
        raise ValueError("unsupported replaced inline image alignment")
    em = boxes.px(style.get("font-size", "16px"))
    lh = boxes.px(style.get("line-height", ""))
    size = boxes.px(child.get(block, ""))
    if min(em, lh, size, image["image_width"], image["image_height"]) <= 0 or lh != em:
        raise ValueError("expected definite image block size and Ahem line-height: 1")
    inline = "height" if mode else "width"
    advance = size * image["image_" + inline] / image["image_" + block]

    # CSS Inline: measure from the line-over edge (right in both vertical
    # modes). Ahem's ascent and x-height are .8em. 'middle' aligns the
    # midpoint with the parent baseline plus half the parent's x-height.
    central = mode and style.get("text-orientation") != "sideways"
    ascent = lh / 2 if central else .8 * em
    baseline = size / 2 if central else size
    if child.get("vertical-align") == "middle":
        baseline = size / 2 + .4 * em
    over, under = max(ascent, baseline), max(lh - ascent, size - baseline)
    span = over + under
    first = last = under if mode else over
    if len(indices) == 2:  # <br> contributes a strut before the image line.
        if mode == "vertical-rl":
            first = span + lh - ascent
        elif mode == "vertical-lr":
            first = lh - ascent
            last += lh
        else:
            first = ascent
            last += lh
        span += lh
    key = "baseline_x" if mode else "baseline_y"
    return dict(min_content=advance, max_content=advance, line_height=span,
                vertical=bool(mode), **{key: first, "last_" + key: last})
