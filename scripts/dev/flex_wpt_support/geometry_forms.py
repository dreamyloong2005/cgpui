"""Input attributes and CSS declaration transport for native HTML-sized controls."""
import re

from .geometry_dimensions import pixels
from .geometry_text import _characters, text_fields


def form(box, node, css, root):
    tag, attrs = node.get("tag"), node.get("attrs", {})
    if tag == "fieldset" and css.get("display") == "flex":
        if not root or "height" in css or any(k.startswith("padding-") for k in css):
            raise ValueError("unsupported fieldset content box")
        box["fieldset"] = True
        return css
    if tag not in ("input", "button", "textarea"):
        return css
    css = dict(css)
    if tag == "button":
        if not root or css.get("display") != "flex" or node["text"].strip():
            raise ValueError("unsupported button contents")
        box["flex_button"] = True
        if "width" not in css:
            box["shrink_to_fit"] = True
    else:
        kind = "textarea" if tag == "textarea" else attrs["type"]
        em = pixels(css["font-size"])
        if kind in ("radio", "checkbox"):
            box[kind + "_em"] = em
        elif kind in ("button", "submit", "reset"):
            label = attrs.get("value")
            if not label or " " in label or css.get("font-family") != "Ahem":
                raise ValueError("expected an Ahem button label")
            box["input_button"] = True
            box.update(text_fields(dict(text=label), css))
            if css.get("white-space") == "pre":
                del css["white-space"]
        elif kind in ("range", "text", "textarea"):
            box["range_em" if kind == "range" else "editor_em"] = em
            box["form_vertical"] = css.get("writing-mode", "horizontal-tb") != "horizontal-tb"
            if kind != "range":
                family = css["font-family"].split(",")[0].strip(' "')
                box.update(_characters("editor_family_", family))
                if text := attrs.get("value", node["text"]):
                    box.update(_characters("editor_char_", text))
                box["editor_cols"] = int(attrs.get("cols", attrs.get("size", 20)))
                box["editor_rows"] = int(attrs.get("rows", 2 if kind == "textarea" else 1))
                if kind == "textarea" and css.get("white-space") == "pre-wrap":
                    del css["white-space"]
        else:
            raise ValueError("unsupported form control")
    if css.get("text-align") == "center":
        del css["text-align"]
    for axis in ("width", "height"):
        value = css.get(axis, "")
        if calc := re.fullmatch(r"calc\((\d+(?:\.\d+)?)% \+ (\d+(?:\.\d+)?)px\)", value):
            box[axis + "_calc_percent"] = float(calc[1])
            box[axis + "_calc_pixels"] = float(calc[2])
            del css[axis]
    return css
