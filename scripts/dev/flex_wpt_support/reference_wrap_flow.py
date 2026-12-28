"""Independent equal-height floats and fixed block stacks for wrap controls."""
from .position_style import PALETTE, edges, px


def appearance(node):
    style = node["style"]
    if node["children"] or "border" not in style:
        raise ValueError("expected atomic painted item")
    name = style.get("background", "transparent")
    fill = PALETTE[name]
    return [node.get("label"), fill, style["border"], ()]


def _dimension(style, axis, natural):
    value = px(style[axis]) if axis in style else natural
    if "max-" + axis in style:
        value = min(value, px(style["max-" + axis]))
    return max(value, px(style.get("min-" + axis, "0")))


def _edge(style):
    thick, kind, _ = style["border"].split()
    if kind not in ("solid", "dotted", "dashed"):
        raise ValueError("unmodeled reference border")
    return px(thick)


def reference(node):
    host = node["style"]
    if host.get("display") or host.keys() - {
            "background", "border", "margin", "margin-bottom", "margin-right", "float", "clear", "font",
            "width", "min-width", "max-width", "height", "min-height", "max-height"}:
        raise ValueError("unexpected wrap reference host")
    edge = _edge(host)
    styles = [child["style"] for child in node["children"]]
    modes = {s.get("float", "none") for s in styles}
    if len(modes) > 1 or modes - {"none", "left"}:
        raise ValueError("unexpected float mixture")
    floating = "left" in modes
    if "width" not in host and (host.get("float") != "left" or not floating and styles):
        raise ValueError("unexpected intrinsic reference width")
    natural = sum(px(s["width"]) + 2 * _edge(s) for s in styles) if "width" not in host else 0
    width = _dimension(host, "width", natural)
    x = y = line = 0
    uneven = False
    tiles = []
    for child in node["children"]:
        s = child["style"]
        if s.keys() - {"background", "border", "margin-top", "margin-left", "width", "height", "float", "visibility"}:
            raise ValueError("unexpected fixed wrap item")
        m = edges(s, "margin")
        w = px(s["width"]) + 2 * _edge(s) if "width" in s else width
        h = px(s["height"]) + 2 * _edge(s)
        if floating:
            if any(m.values()) or w > width:
                raise ValueError("unsupported floated control offset")
            if x + w > width:
                if uneven:
                    raise ValueError("nonrectangular float wrapping")
                x, y, line = 0, y + line, 0
            uneven |= bool(h != line and line)
            line = max(h, line)
        rect = [x + edge + m["margin_left"], y + edge + m["margin_top"], w, h]
        if s.get("visibility") != "hidden":
            tiles.append((appearance(child), rect))
        if floating:
            x += w
        else:
            y += m["margin_top"] + h
    if floating and host.get("float") != "left" and "height" not in host:
        raise ValueError("uncleared control")
    height = _dimension(host, "height", y + line)
    return [[0, 0, width + 2 * edge, height + 2 * edge], tiles]
