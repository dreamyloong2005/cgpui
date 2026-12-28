"""Read the separate reference document. No balancing or native layout here."""
from .balance_boxes import appearance, border, paint, px
from .balance_source import Source, cascade
from .reference_blocks import reference_blocks
from .reference_css import cascade as block_styles
from .reference_source import Diagram


def _length(value, basis):
    if value is None:
        return None
    if value.endswith("%") and basis is not None:
        return int(value[:-1]) * basis / 100
    return px(value)


def _item(style, width, height, column):
    if style.keys() - {"width", "height", "aspect-ratio", "background", "flex-shrink"}:
        raise ValueError("not a fixed reference item")
    w = _length(style.get("width"), width)
    h = _length(style.get("height"), height)
    if "aspect-ratio" in style:
        if style["aspect-ratio"] != "1" or (w is None) == (h is None):
            raise ValueError("expected square with one definite dimension")
        w = h = w if w is not None else h
    main, cross = (h, w) if column else (w, h)
    if main is None or style.get("flex-shrink", "0") != "0":
        raise ValueError("reference needs flexible sizing")
    return main, cross


def _rects(root, body):
    s = root["style"]
    if (s.keys() - {"display", "width", "height", "gap", "row-gap", "column-gap", "padding",
                    "padding-right", "border", "flex-wrap", "flex-direction"} or
            s.get("display") != "flex" or s.get("flex-wrap", "nowrap") not in {"nowrap", "wrap", "wrap-reverse"}
            or s.get("flex-direction", "row") not in {"row", "column"}):
        raise ValueError("reference is not an ordinary fixed-item strip")
    column = s.get("flex-direction") == "column"
    wrap = s.get("flex-wrap", "nowrap")
    pad = px(s.get("padding", "0px"))
    right = px(s.get("padding-right", s.get("padding", "0px")))
    edge = border(s.get("border", "solid 0px"))
    inset = pad + edge
    width = px(s["width"]) if "width" in s else None
    if width is None and body.get("width") != "max-content":
        width = px(body.get("width", "784px")) - inset - right - edge
    height = _length(s.get("height"), px(body["height"]) if "height" in body else None)
    main, cross = (height, width) if column else (width, height)
    if main is None:
        raise ValueError("missing reference strip extent")
    row, col = (px(s.get(side + "-gap", s.get("gap", "0px"))) for side in ("row", "column"))
    gap, between = (row, col) if column else (col, row)

    # The controls use transparent spacer items to force specific breaks
    # in a normal, non-balanced strip. Keep the spacers until painting.
    strips, used = [[]], 0
    for node in root["children"]:
        size, depth = _item(node["style"], width, height, column)
        if strips[-1] and wrap != "nowrap" and used + gap + size > main:
            strips.append([])
            used = 0
        if strips[-1]:
            used += gap
        if used + size > main and node["style"].get("flex-shrink") != "0":
            raise ValueError("reference needs shrinking")
        strips[-1].append((used, size, depth))
        used += size
    depths = [max(d or 0 for _, _, d in strip) for strip in strips]
    natural = sum(depths) + between * (len(strips) - 1)
    if cross is None:
        cross = natural
    extra = max(0, cross - natural) / len(strips)
    w, h = (cross, main) if column else (main, cross)
    frames = [[0, 0, w + inset + right + edge, h + 2 * inset]]
    cursor = 0
    for strip, depth in zip(strips, depths, strict=True):
        depth += extra
        for pos, size, extent in strip:
            extent = depth if extent is None else extent
            side = cross - cursor - extent if wrap == "wrap-reverse" else cursor
            x, y, w, h = (side, pos, extent, size) if column else (pos, side, size, extent)
            frames.append([inset + x, inset + y, w, h])
        cursor += depth + between
    return frames


def expected(path, url, caption):
    if url == "/css/reference/ref-filled-green-100px-square.xht":
        diagram = Diagram(path, url)
        if diagram.caption != caption:
            raise ValueError("reference caption mismatch")
        block_styles(diagram)
        return reference_blocks(diagram)
    source = Source(path, url)
    if source.refs or source.executable or source.caption != caption:
        raise ValueError("reference is dynamic, chained or has a different caption")
    body = cascade(source)
    root, = source.roots
    return paint(appearance(root, body), _rects(root, body))
