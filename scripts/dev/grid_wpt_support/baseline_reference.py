"""Independent Ahem line boxes for the floated Grid baseline references."""
from . import reference

MARGINS = {"margin-" + k for k in reference.SIDES}
FONT = reference.TEXT | {"writing-mode", "text-orientation", "direction"}
ITEM = FONT | MARGINS | reference.BORDER | {"padding-" + k for k in reference.SIDES}


def metrics(s):
    return (s.get("font-family") == "Ahem" and s.get("text-orientation") == "sideways"
            and s.get("writing-mode") in (None, "vertical-lr", "vertical-rl")
            and s.get("line-height") == s.get("font-size", "16px"))


def _shift(rects, x, y):
    return [[a+x, b+y, *rest] for a, b, *rest in rects]


def _inline(style, vertical):
    em = reference.length(style.get("font-size", "16px"))

    def edges(prefix, suffix=""):
        return [reference.length(style.get(prefix + k + suffix, "0px")) for k in reference.SIDES]

    mt, mr, mb, ml = edges("margin-")
    pt, pr, pb, pl = edges("padding-")
    border = edges("border-", "-width")
    bt, br, bb, bl = border
    w, h = bl + pl + em + pr + br, bt + pt + em + pb + bb
    rects = reference.frame(style, ml, mt, w, h, border)
    w, h = w + ml + mr, h + mt + mb
    x, y = ml + bl + pl, mt + bt + pt
    upright = "writing-mode" not in style
    color = reference.color(style.get("color", "rgb(0, 0, 0)"))
    if not color or min(w, h, em) <= 0 or min(mt, mr, mb, ml) < 0:
        raise ValueError("invalid Ahem inline box")
    if upright:
        rects.append([x, y, em, .8*em, *color])
    else:
        rects.append([x + .2*em, y, .8*em, em, *color])
    # Alphabetic baseline measured from the physical line-under edge.
    # Orthogonal inline-blocks synthesize it at the under margin edge.
    under = (0 if vertical == upright else x + .2*em if vertical else h-y-.8*em)
    if style.get("vertical-align") == "bottom":
        under = None
    return (h, w, under, rects) if vertical else (w, h, under, rects)


def _area(area, glyph, vertical):
    # A single inline-block with a fixed advance may have a *smaller*
    # content box than its only child. Preserve that overflow and its
    # alphabetic baseline, including the reversed block axis in vertical-rl.
    if (area.keys() - FONT - {"width", "height", "float"}
            or area.get("writing-mode") != glyph.get("writing-mode")
            or area.get("font-size") != glyph.get("font-size")
            or glyph.keys() - ITEM or glyph.get("display", "block") not in ("block", "inline-block")):
        raise ValueError("unsupported inline area")
    advance, breadth, under, ink = _inline(glyph, vertical)
    w, h = (breadth, advance) if vertical else (advance, breadth)
    W = reference.length(area["width"]) if "width" in area else w
    H = reference.length(area["height"]) if "height" in area else h
    sideways = "writing-mode" in area
    if (min(W, H) <= 0 or (glyph.get("display") != "inline-block"
                           and ("height" if sideways else "width") in area)):
        raise ValueError("unsupported baseline block size")
    rtl = area.get("direction") == "rtl"
    dx = W-w if (area.get("writing-mode") == "vertical-rl" if sideways else rtl) else 0
    dy = H-h if sideways and rtl else 0
    if sideways == vertical:
        under += dx if vertical else H-h-dy
    ink = _shift(ink, dx, dy)
    return (H, W, under, ink) if vertical else (W, H, under, ink)


def _line(style, line, floating):
    vertical = "writing-mode" in style
    rtl = style.get("direction") == "rtl"
    em = reference.length(style.get("font-size", "16px"))
    below = max([.2*em] + [b for _, _, b, _ in line if b is not None])
    above = max([.8*em] + [h-b for _, h, b, _ in line if b is not None])
    breadth = max([above + below] + [h for _, h, b, _ in line if b is None])
    if floating:
        if not vertical or rtl:
            raise ValueError("unsupported baseline float progression")
        breadth = max(h for _, h, _, _ in line)
    used = sum(w for w, *_ in line)
    w, h = (breadth, used) if vertical else (used, breadth)
    if "width" in style:
        w = reference.length(style["width"])
    if "height" in style:
        h = reference.length(style["height"])
    if used > (h if vertical else w) or not (0 < w < 700 and 0 < h < 500):
        raise ValueError("possibly wrapped inline reference")
    cursor, rects = 0, []
    for advance, size, under, children in line:
        along = (h if vertical else w) - cursor - advance if rtl else cursor
        if vertical:
            x = w - (size if floating else breadth) if style["writing-mode"] == "vertical-rl" else 0
            x += below-under if not floating and under is not None else 0
            y = along
        else:
            x, y = along, breadth-size if under is None else above-size+under
        rects.extend(_shift(children, x, y))
        cursor += advance
    return w, h, rects


def layout(nodes, styles, root, end, inset, margin):
    children = {i: [] for i in range(root, end)}
    for i in range(root+1, end):
        n, s = nodes[i], styles[i]
        if (n["tag"] != "div" or not root <= n["parent"] < i or not metrics(s)
                or s.get("direction") != styles[root].get("direction")):
            raise ValueError("unsupported baseline reference descendant")
        children[n["parent"]].append(i)

    def group(parent):
        indices = children[parent]
        floating = all(styles[i].get("float") == "left" for i in indices)
        text = nodes[parent]["text"]
        if (not indices or text.strip(reference.SPACE) or
                (not floating and text and len(set(nodes[parent].get("offsets", ()))) != 1)):
            raise ValueError("unexpected baseline reference whitespace")
        line = []
        vertical = "writing-mode" in styles[parent]
        for i in indices:
            n, s = nodes[i], styles[i]
            if (s.get("display", "block") != ("block" if floating else "inline-block")
                    or s.get("float") != ("left" if floating else None)):
                raise ValueError("mixed inline and floating reference")
            if (n["text"] == "É" and not children[i] and s.keys() <= ITEM | {"vertical-align", "float"}
                    and s.get("vertical-align", "baseline") in ("baseline", "bottom")):
                line.append(_inline(s, vertical))
            elif (not n["text"] and len(children[i]) == 1
                  and nodes[j := children[i][0]]["text"] == "É" and not children[j]):
                line.append(_area(s, styles[j], vertical))
            elif (parent == root and floating and "writing-mode" in s
                  and s.keys() <= FONT | {"margin-left", "margin-right", "float"}):
                w, h, ink = group(i)
                left = reference.length(s.get("margin-left", "0px"))
                right = reference.length(s.get("margin-right", "0px"))
                if min(left, right) < 0:
                    raise ValueError("negative baseline float margin")
                line.append((h, left+w+right, None, _shift(ink, left, 0)))
            else:
                raise ValueError("unsupported baseline inline item")
        return _line(styles[parent], line, floating)

    w, h, rects = group(root)
    if w + margin > 784:
        raise ValueError("oversized baseline float")
    frame = reference.frame(styles[root], inset, inset, w, h, [0]*4)
    return frame + _shift(rects, inset, inset)
