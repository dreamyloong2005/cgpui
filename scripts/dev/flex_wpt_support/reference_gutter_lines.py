"""Fixed, non-shrinking controls: margins and explicit tracks without a Flex solver."""
from .position_style import edges, px


def frame(style):
    edge = px(style.get("border", "0").split()[0])
    size = [px(style[k]) if k in style else None for k in ("width", "height")]
    return edge, size


def _item(node, axis):
    style = node["style"]
    mt, mr, mb, ml = edges(style, "margin", auto=True).values()
    if node["children"] or node.get("text") or style.keys() - {
            "margin-left", "margin-right", "margin-bottom", "margin-top", "background",
            "border", "width", "height", "writing-mode", "flex"}:
        raise ValueError("unsupported reference item")
    e, size = frame(style)
    start, end = [ml, mt], [mr, mb]
    def ext(i):
        a, b = start[i], end[i]
        dim = size[i] + 2*e
        return (dim, a, b, dim + sum(v for v in (a, b) if v != "auto"))
    return ext(axis), ext(1-axis)


def _spacing(style, space, count):
    if style in ("start", "flex-start"):
        return 0, 0
    if style == "flex-end":
        return space, 0
    if style == "space-around":
        return (space / (2*count), space / count) if space >= 0 else (0, 0)
    raise ValueError("unexpected track alignment")


def _pack(items, main, gap, wrap):
    lines, used = [[]], 0
    for item in items:
        size = item[0][-1]
        if wrap and lines[-1] and used + gap + size > main:
            lines.append([])
            used = 0
        used += size + (gap if lines[-1] else 0)
        lines[-1].append(item)
    return lines


def strip(host):
    s = host["style"]
    if s["display"] != "flex" or s.get("writing-mode") not in (None, "vertical-lr") or not host["children"]:
        raise ValueError("unexpected strip")
    edge, size = frame(s)
    direction, wrap = s["flex-flow"].split()
    column = direction == "column"
    axis = int(column != ("writing-mode" in s))
    inline, block = (px(s.get(p + "-gap", "0")) for p in ("column", "row"))
    gap, separation = (block, inline) if column else (inline, block)
    m = size[axis]
    lines = _pack([_item(n, axis) for n in host["children"]], m, gap, s.get("flex-wrap", wrap) == "wrap")
    depths = [max(c[-1] for _, c in line) for line in lines]
    depth = sum(depths) + separation*(len(lines)-1)
    if size[1-axis] is None:
        size[1-axis] = depth
    start, step = _spacing(s["align-content"], size[1-axis]-depth, len(lines))
    frames = [[0, 0, size[0]+2*edge, size[1]+2*edge]]
    for line, d in zip(lines, depths, strict=True):
        free = m - sum(a[-1] for a, _ in line) - gap*(len(line)-1)
        autos = sum(a.count("auto") for a, _ in line)
        if free < 0:
            raise ValueError("reference may shrink")
        share = free / autos if autos else 0
        x, extra = _spacing(s["justify-content"], 0 if autos else free, len(line))
        for (w, before, after, _), (h, top, bottom, _) in line:
            if top == "auto" and d != h:
                raise ValueError("unresolved cross margin")
            x += share if before == "auto" else before
            y = start + (0 if top == "auto" else top)
            frames.append([y+edge, x+edge, h, w] if axis else [x+edge, y+edge, w, h])
            x += w + gap + extra + (share if after == "auto" else after)
        start += d + separation + step
    return frames
