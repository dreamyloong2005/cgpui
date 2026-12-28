"""Fixed outer hosts, separately rendered block controls and native flex requests."""
from .position_style import dimensions, edges, px


def native(node):
    """One complete Flex tree. Child indices always follow the original source."""
    style = node["style"]
    if style["display"] not in ("flex", "inline flex", "-webkit-box") or not node["children"]:
        raise ValueError("missing flex root")
    box, outer = dimensions(style)
    colors, children, positioned = [outer], [], []
    for item in node["children"]:
        css = item["style"]
        if item["children"] or css.get("display", "block") not in ("block", "grid", "flex"):
            raise ValueError("unmeasured descendant")
        if css.get("display") == "grid" and not {"width", "height"} <= css.keys():
            raise ValueError("intrinsic grid dimensions")
        child, paint = dimensions(css, child=True)
        if css.get("display") == "flex":
            child["flex"] = True
        children.append(child)
        colors.append(paint)
        if "absolute" in child:
            positioned.append(len(children))
    order = [i for i in range(len(colors)) if i not in positioned] + positioned
    return dict(box, children=children), dict(colors=colors, order=order)


def _underlay(node):
    s = node["style"]
    if (node["children"] or s.get("position") != "absolute" or s.get("z-index") != "-1"
            or s.keys() != {"position", "background-color", "width", "height", "z-index"}):
        raise ValueError("unsupported positioned backdrop")
    from .position_style import PALETTE
    return [0, 0, px(s["width"]), px(s["height"]), PALETTE[s["background-color"]]]


def _flex(node):
    if node["style"].get("display") == "flex":
        return node
    # A single fixed-size Grid/block wrapper establishes an identical
    # static origin. Never use this reduction for tracks, sizing or offsets.
    inner, = node["children"]
    s = node["style"]
    if (s.get("display", "block") not in ("grid", "block") or s.get("position") != "relative" or
            s.keys() - {"display", "position", "width", "height"} or
            any(s[axis] != inner["style"][axis] for axis in ("width", "height"))):
        raise ValueError("unsupported outer containing block")
    return inner


def panels(diagram):
    backdrop, boxes, layers = [], [], []
    for node in diagram.roots:
        if node["style"].get("z-index"):
            if backdrop or boxes:
                raise ValueError("misplaced backdrop")
            backdrop.append(_underlay(node))
            continue
        flex = _flex(node)
        style = flex["style"]
        box, layer = native(flex)
        if style.get("position") not in (None, "relative", "fixed") or "float" in style:
            raise ValueError("unhandled outer positioning")
        margins = edges(style, "margin")
        if margins["margin_top"] or margins["margin_right"]:
            raise ValueError("unexpected outer margin")
        layer.update(x=margins["margin_left"] + px(style.get("left", "0")),
                     y=px(style.get("top", "0")), below=margins["margin_bottom"])
        boxes.append(box)
        layers.append(layer)
    if not boxes:
        raise ValueError("empty positioned diagram")
    return dict(boxes=boxes, backdrop=backdrop, layers=layers)


def blocks(diagram):
    """Fixed rectangular controls are calculated with no call to Flex."""
    ink, y = [], 0
    for node in diagram.roots:
        style = node["style"]
        if (style.keys() - {"width", "height", "background", "background-color", "margin-bottom",
                            "display", "position", "top", "left"} or
                style.get("display", "block") != "block"):
            raise ValueError("unsupported reference panel")
        box, paint = dimensions(style)
        x = px(style.get("left", "0"))
        y += px(style.get("top", "0"))
        ink.append([x, y, box["width"], box["height"], paint["fill"]])
        for child in node["children"]:
            s = child["style"]
            if (child["children"] or style.get("position") != "fixed" or s.get("position") != "absolute"
                    or s.keys() - {"width", "height", "background", "position", "top", "left"}):
                raise ValueError("unsupported fixed reference descendant")
            leaf, color = dimensions(s, child=True)
            ink.append([x + leaf["left"], y + leaf["top"], leaf["width"], leaf["height"], color["fill"]])
        y += box["height"] + px(style.get("margin-bottom", "0"))
    return ink
