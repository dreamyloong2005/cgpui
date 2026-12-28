"""Translate computed declarations into native model inputs; no used sizes."""
from fractions import Fraction
import re
from .geometry_dimensions import EDGES, pixels, size_field, edge_fields
from .geometry_text import text_fields
from .geometry_grid import grid_inputs
from .geometry_forms import form
from .geometry_table import table_inputs, ROLES

FLEX = {"flex", "inline-flex"}
SIZE = {f"{p}{axis}" for p in ("", "min-", "max-") for axis in ("width", "height")}
PROPERTIES = {"align-content", "justify-content", "align-items", "align-self", "flex-grow",
              "flex-shrink", "flex-basis", "flex-wrap", "flex-direction", "order", "box-sizing",
              "column-gap", "row-gap", "visibility", "direction", "writing-mode", "text-orientation"}
PAINT = {"background-color", "color", "outline-style", "opacity", "z-index", "font-size",
         "font-family", "font-weight", "line-height", "font-style", "letter-spacing",
         "selected", "wrapper", "clear", "float", "native-grid-root"}


def native_box(node, style, parent, root):
    display = style.get("display", "block")
    if display == "none" and ("display", "none") in node.get("style_changes", ()):
        if root or node.get("offsets") or node["text"].strip() or style.get("position") != "absolute":
            raise ValueError("only a nested absolute leaf may lose its principal box")
        return dict(style="", no_box=True)
    label = node.get("tag") == "label" and not node.get("offsets") and style.get("font-family") == "Ahem"
    if display not in FLEX | ROLES.keys() | {"block", "inline-block", "grid"} and not (display == "inline" and ("image" in node or label)):
        raise ValueError("unsupported display: " + display)
    if style.get("position") not in (None, "relative", "absolute", "fixed"):
        raise ValueError("unsupported position")
    if style.get("position") == "fixed" and (root or style.keys() - {"position", "selected"} or
            node.get("offsets") or node["text"].strip() or parent.get("display") not in FLEX):
        raise ValueError("nonempty or non-flex fixed-position child")
    box = dict(node.get("image", {}))
    if node.get("tag") in ("select", "option") and not node.get("closed_select"):
        raise ValueError("unsupported select host")
    table = table_inputs(box, node, display)
    style = form(box, node, style, root)
    box.update(text_fields(node, style))
    if display in ("inline-block", "inline"):
        box["inline_block"] = True
    css = []
    props = grid_inputs(box, css, style, parent, root) or PROPERTIES
    if display in FLEX:
        box["flex"] = True
        css.append("display:" + display)
    if style.get("position") == "absolute":
        box["absolute"] = True
    if style.get("position") == "fixed":
        box["fixed"] = True
    if style.get("float") == "left" and not root:
        box["float_left"] = True
    if not root:
        for key, default in (("direction", "ltr"), ("writing-mode", "horizontal-tb")):
            if key in parent and key not in style:
                css.append(f"{key}:{default}")
    edge_fields(box, style)
    for key, value in sorted(style.items()):
        if key in PAINT or key in ("position", "display") or key in EDGES:
            continue
        if table and (key, value) in {("vertical-align", "middle"), ("text-align", "center")}:
            continue
        if table and key == "text-align" and not node["text"].strip() and value in ("start", "-webkit-center"):
            continue
        if key == "border-radius" and "radio_em" in box and value == "50%":
            continue
        if key == "vertical-align" and (box.get("inline_block") or root and display == "inline-flex") and value == "top":
            continue
        if key == "text-align" and value == "center" and (not node["text"].strip() or "width" in style and "height" in style):
            continue  # Inline positioning does not change a fixed-size label's border box.
        if key == "white-space" and value == "nowrap" and len(node["text"].split()) == 1 and not node.get("offsets"):
            continue
        if key == "white-space" and value == "nowrap" and not node["text"].strip() and display not in FLEX:
            box["nowrap"] = True
            continue
        if key in props:
            css.append(f"{key}:{value}")
        elif key == "width" and value == "calc-size(auto, size)" and root and style.get("float"):
            box["shrink_to_fit"] = True  # Identity calculation on a floated auto width.
        elif key == "contain" and value in ("strict", "size", "size layout", "layout size") and not root:
            if display == "grid":
                css.append("contain:" + value)
            if value == "strict":
                box["contain_strict"] = True
            else:
                box["contain_layout_size" if "layout" in value else "contain_size"] = True
        elif key in SIZE:
            size_field(box, key.replace("-", "_"), value)
        elif key.startswith(("margin-", "padding-", "border-")):
            continue
        elif key in ("overflow-x", "overflow-y"):
            # CGPUI scrollbars overlay content; there is no reserved gutter.
            box["scrollable_" + key[-1]] = value in ("auto", "hidden", "scroll")
            if value == "clip" and style.get("overflow-x") == style.get("overflow-y"):
                box["clip_overflow"] = True
        elif key == "aspect-ratio":
            if value.startswith("auto ") and "image" in node:
                continue  # Known, successfully loaded intrinsic sizes take precedence.
            if not re.fullmatch(r"[\d.]+(?: / [\d.]+)?", value):
                raise ValueError("unsupported aspect ratio")
            a, _, b = value.partition(" / ")
            box["ratio"] = float(Fraction(a) / Fraction(b or "1"))
        else:
            raise ValueError(f"unsupported geometry property: {key}")
    box["style"] = ";".join(css)
    return box


def available(box, style, ancestor, body):
    """Only pass definite available space, never the expected border size."""
    if style.get("float") and "width" not in style:
        box["shrink_to_fit"] = True
    # The outer formatting context determines the fill axis. An orthogonal
    # child of a horizontal auto-height parent must not fill the viewport.
    vertical = ancestor.get("writing-mode", "horizontal-tb") != "horizontal-tb"
    for axis, sides in (("width", EDGES[:2]), ("height", EDGES[2:])):
        percentage = any(prefix + axis + "_percent" in box for prefix in ("", "min_", "max_"))
        percentage |= "min_" + axis + "_fit_content" in box
        stretched = box.get("absolute") and all(side in box for side in sides)
        if not percentage and (axis in style or not stretched and (axis == "width") == vertical):
            continue
        if stretched and not ancestor.get("position"):
            raise ValueError("non-local absolute positioning")
        padding = sum(pixels(ancestor.get(f"padding-{side}", "0px")) for side in sides)
        border = sum(pixels(ancestor.get(f"border-{side}-width", "0px")) for side in sides)
        if axis in ancestor:
            size = pixels(ancestor[axis])
            if ancestor.get("box-sizing") == "border-box":
                size = max(0, size - padding - border)
        elif axis == "width":
            size = 800 - body["left"] - body["right"] - padding - border
            size -= sum(pixels(ancestor.get(f"margin-{side}", "0px")) for side in sides)
            if ancestor.get("display") in ("inline-block", "inline-flex") or ancestor.get("float"):
                if percentage or "max-width" not in ancestor:
                    raise ValueError("intrinsically sized containing block")
                if padding or border or any(k.startswith(("padding-", "margin-", "border-")) for k in style):
                    raise ValueError("decorated shrink-to-fit wrapper")
                size = min(size, pixels(ancestor["max-width"]))
                box["max_width"] = min(size, box.get("max_width", size))
                box["shrink_to_fit"] = True
        else:
            continue
        box["available_" + axis] = size + (padding if stretched else 0)
