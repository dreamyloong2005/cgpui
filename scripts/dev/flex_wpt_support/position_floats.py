"""Strip equivalent float/clear hosts; compare all surviving paired panels."""
from .position_panels import native
from .position_pixels import paint
from .position_style import dimensions, edges, px


def _rows(diagram):
    for group in diagram.roots:
        if group["style"]:
            raise ValueError("unsupported float panel host")
        row = []
        for node in group["children"]:
            if node["style"] == {"display": "none"}:
                continue
            if node["tag"] == "br" and node["style"] == {"clear": "both"}:
                if row:
                    yield row
                    row = []
            elif node["style"].get("float") == "left":
                row.append(node)
            else:
                raise ValueError("unsupported float panel")
        if row:
            raise ValueError("uncleared final float")


def _fixed(style):
    box, visual = dimensions(style)
    if style.get("display") != "block" or not {"width", "height"} <= box.keys():
        raise ValueError("expected fixed block control")
    if style.keys() - {"float", "display", "width", "height", "margin-right", "margin-bottom",
                       "border", "padding", "background"}:
        raise ValueError("unexpected reference box fields")
    width, height = box["width"], box["height"]
    for kind in ("border_", "padding_"):
        width += box[kind + "left"] + box[kind + "right"]
        height += box[kind + "top"] + box[kind + "bottom"]
    return width, height, box, visual


def _control(node, parent):
    if (node["children"] or node["style"].keys() -
            {"width", "height", "background", "margin", "margin-top", "margin-left",
             "margin-bottom", "margin-right"}):
        raise ValueError("unsupported float control item")
    child, appearance = dimensions(node["style"], child=True)
    x = parent["border_left"] + parent["padding_left"] + child["margin_left"]
    y = parent["border_top"] + parent["padding_top"] + child["margin_top"]
    return [x, y, child["width"], child["height"]], appearance


def floats(test, reference):
    boxes, layers, ink = [], [], []
    cy = 0
    for source, controls in zip(_rows(test), _rows(reference), strict=True):
        cx, advance = 0, 0
        for node, control in zip(source, controls, strict=True):
            s = node["style"]
            if edges(s, "margin") != edges(control["style"], "margin"):
                raise ValueError("unequal float margins")
            box, layer = native(node)
            boxes.append(box)
            width, height, fixed, visual = _fixed(control["style"])
            if not all(box[k] == v for k, v in fixed.items() if k != "style"):
                raise ValueError("unequal outer float dimensions")
            x, y = cx, cy
            layers.append(dict(layer, x=x, y=y, advance=0, outer=[width, height]))
            ink.extend(paint([x, y, width, height], visual))
            leaf, = control["children"]
            (left, top, w, h), color = _control(leaf, fixed)
            ink.extend(paint([x + left, y + top, w, h], color))
            cx += width + px(s.get("margin-right", "0"))
            advance = max(advance, height + px(s.get("margin-bottom", "0")))
        if cx > 784:
            raise ValueError("unexpected wrapping in float comparison")
        cy += advance
    if not boxes:
        raise ValueError("empty float comparison")
    return dict(boxes=boxes, layers=layers, expected=ink, comparison="caption-relative-solid-rgb")
