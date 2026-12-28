"""Lay out ordinary margin controls in logical coordinates, without CGPUI Flex."""
from .gap_sections import length


def _margins(style, axis, basis, em):
    prefix = "margin-" + axis
    return [length(style.get(prefix + "-" + side, style.get(prefix, "0")), basis, em)
            for side in ("start", "end")]


def _lines(control, labels, main, column, vertical, inline, block, em):
    along, across = ("block", "inline") if column else ("inline", "block")
    wrap = control["style"].get("flex-wrap") == "wrap"
    strips, used = [[]], 0
    for node in control["children"]:
        s = node["style"]
        width = length(s.get("width"), block if vertical else inline, em)
        i = length(s.get("inline-size"), inline, em)
        b = length(s.get("block-size"), block, em)
        if width is not None:
            if (b if vertical else i) is not None:
                raise ValueError("ambiguous reference dimensions")
            if vertical:
                b = width
            else:
                i = width
        if "text" in node:
            frame, = next(labels)
            x, y, w, h = frame
            if x or y or min(w, h) <= 0:
                raise ValueError("invalid standalone text measurements")
            text_i, text_b = (h, w) if vertical else (w, h)
        else:
            text_i = text_b = 0
        base, depth = (b, i) if column else (i, b)
        advance, natural = (text_b, text_i) if column else (text_i, text_b)
        if base is None:
            base = advance
        left, right = _margins(s, along, inline, em)
        top, bottom = _margins(s, across, inline, em)
        outer = left + base + right
        if wrap and strips[-1] and used + outer > main:
            strips.append([])
            used = 0
        if "flex" in s and (s["flex"] != "1 1 auto" or base or "text" in node):
            raise ValueError("only equal empty reference items may grow")
        strips[-1].append(dict(before=left, after=right, start=top, end=bottom, grow="flex" in s,
                               base=base, outer=outer, depth=depth, natural=natural))
        used += outer
    return strips


def expected(spec, measurements):
    host, em = spec["control"], spec["em"]
    s = host["style"]
    vertical, column = "writing-mode" in s, s.get("flex-direction") == "column"
    inline = length(s.get("inline-size"), None, em)
    if inline is None and s["display"] == "flex":
        inline = spec["body"]
    block = length(s.get("block-size"), None, em)
    main, cross = (block, inline) if column else (inline, block)
    labels = iter(measurements)
    strips = _lines(host, labels, main, column, vertical, inline, block, em)
    if list(labels):
        raise ValueError("extra text measurements")
    advances = [sum(n["outer"] for n in strip) for strip in strips]
    depths = [max(n["start"] + (n["natural"] if n["depth"] is None else n["depth"]) +
                  n["end"] for n in strip) for strip in strips]
    if main is None:
        main = max(advances)
    if cross is None:
        cross = sum(depths)
    inline, block = (cross, main) if column else (main, cross)
    if inline > spec["body"]:
        raise ValueError("reference needs shrink-to-fit")
    width, height = (block, inline) if vertical else (inline, block)
    frames = [[0, 0, width, height]]
    extra = max(0, cross - sum(depths)) / len(strips)
    y = 0
    for strip, advance, depth in zip(strips, advances, depths, strict=True):
        if advance > main:
            raise ValueError("reference needs shrinking")
        depth += extra
        count = sum(n["grow"] for n in strip)
        share = (main - advance) / count if count else 0
        x = 0
        for n in strip:
            x += n["before"]
            size = n["base"] + (share if n["grow"] else 0)
            extent = depth - n["start"] - n["end"] if n["depth"] is None else n["depth"]
            a, b = (x, size), (y + n["start"], extent)
            (ip, di), (bp, db) = (b, a) if column else (a, b)
            if s.get("direction") == "rtl":
                ip = inline - ip - di
            if s.get("writing-mode") == "vertical-rl":
                bp = block - bp - db
            frames.append([bp, ip, db, di] if vertical else [ip, bp, di, db])
            x += size + n["after"]
        y += depth
    return frames
