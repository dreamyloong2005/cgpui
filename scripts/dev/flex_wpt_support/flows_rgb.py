"""Project nested native image/box scenes in root-relative coordinates."""
from .geometry_boxes import native_box
from . import flows_ahem
from .position_style import PALETTE, SIDES, edges, px
from .reference_pixels import compare_ink


def fill(style):
    return PALETTE[style.get("background", style.get("background-color", "transparent"))]


def border(style):
    if style.get("border", "0") == "0":
        return 0, None
    size, kind, color = style["border"].split()
    if kind != "solid":
        raise ValueError("unmodeled border")
    return px(size), PALETTE[color]


def outline(rect, size, ink):
    if ink is None:
        return
    x, y, w, h = rect
    for left in (x, x + w - size):
        yield [left, y, size, h, ink]
    for top in (y, y + h - size):
        yield [x, top, w, size, ink]


def _box(node, layer, parent=None):
    s = flows_ahem.style(node)
    if s.keys() & {"order", "z-index", "visibility", "opacity", "float"}:
        raise ValueError("not a solid flow layer")
    css = {k: "0px" if v == "0" else v for k, v in s.items()
           if k not in ("border", "margin", "padding", "background", "background-color")}
    if css.get("overflow") in ("hidden", "auto") and not node["children"]:
        value = css.pop("overflow")
        css.update({"overflow-x": value, "overflow-y": value})
    if css.get("aspect-ratio") == "auto":
        css.pop("aspect-ratio")
    if css.get("position") == "static":
        for k in ("position", *SIDES):
            css.pop(k, None)
    if css.get("position") == "absolute" and parent and parent.get("position") != "relative":
        raise ValueError("absolute box lacks local containing block")
    shorthand = [f"{k}:{css.pop(k)}" for k in ("flex", "flex-flow") if k in css]
    b = native_box(dict(node, text=node.get("text", "")), css, parent or {}, parent is None)
    b["style"] = ";".join(filter(None, [b["style"], *shorthand]))
    pad = edges(s, "padding")
    size, color = border(s)
    b.update({k: v for k, v in (edges(s, "margin") | pad).items() if v})
    if size:
        b.update({"border_" + side: size for side in SIDES})
    if node.get("fill") is not None:
        if size or fill(s) is not None:
            raise ValueError("unexpected image decorations")
        layer.append(dict(fill=node["fill"], content=list(pad.values())))
    else:
        layer.append(dict(fill=fill(s), border=[size, color]))
        if node.get("text"):
            layer[-1]["ahem"] = flows_ahem.run(node, s)
        if node.get("tag") == "img" and node.get("image", {}).get("svg_no_ratio"):
            layer[-1]["blank_svg"] = True
    if s.get("position") == "relative":
        layer[-1]["relative"] = True
    if node["children"]:
        b["children"] = [_box(child, layer, s) for child in node["children"]]
    return b


def build(doc):
    boxes, layers, behind = [], [], []
    for node in doc.roots:
        s = node["style"]
        if s.get("position") == "absolute" and not node["children"]:
            if (boxes or s.keys() - {"position", "top", "left", "z-index", "width", "height",
                                      "background", "background-color"} or s.get("z-index", "-1") != "-1"):
                raise ValueError("unsupported backdrop")
            behind.append([px(s.get("left", "0")), px(s.get("top", "0")), px(s["width"]), px(s["height"]), fill(s)])
            continue
        width, advance, under = doc.available, None, None
        if s.get("display") != "flex":
            node, = node["children"]
            if s.keys() == {"height", "position"} and s["position"] == "relative":
                advance = px(s["height"])
            elif s.keys() in ({"width", "background"}, {"width", "height", "background"},
                              {"width", "font", "color"}):
                width, under = px(s["width"]), fill(s)
                if "height" in s:
                    advance = px(s["height"])
            else:
                raise ValueError("unexpected ordinary outer block")
            s = node["style"]
        if s.get("display") != "flex":
            raise ValueError("missing Flex subject")
        ink = []
        box = _box(node, ink)
        box["available_width"] = width
        if advance is not None:
            box["available_height"] = advance
            if box.get("absolute"):
                box["shrink_to_fit"] = True
        boxes.append(box)
        layers.append(dict(ink=ink, advance=advance, width=width, under=under,
                           x=box.get("left", 0), y=box.get("top", 0)))
    if not boxes:
        raise ValueError("missing native query")
    return dict(boxes=boxes, layers=layers, backdrop=behind, comparison="caption-relative-solid-rgb",
                paint_flows=True)


def compare(case, results):
    ink, y = list(case["backdrop"]), 0
    for layer, frames in zip(case["layers"], results, strict=True):
        height = frames[0][3]
        if layer["under"] is not None:
            ink.append([0, y, layer["width"], layer["advance"] or height, layer["under"]])
        for meta, (x, top, w, h) in zip(layer["ink"], frames, strict=True):
            x, top = x + layer["x"], top + y + layer["y"]
            if "content" in meta:
                t, r, b, l = meta["content"]
                x, top, w, h = x + l, top + t, w - l - r, h - t - b
            if meta["fill"] is not None:
                ink.append([x, top, w, h, meta["fill"]])
            if "border" in meta:
                ink.extend(outline([x, top, w, h], *meta["border"]))
            if "ahem" in meta:
                ink.extend(flows_ahem.glyphs(meta["ahem"], [x, top, w, h]))
        y += height if layer["advance"] is None else layer["advance"]
    return compare_ink(case, ink)
