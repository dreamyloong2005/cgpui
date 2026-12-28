"""Translate author sizes and the native font and form model for one document."""
from .geometry_forms import form
from .geometry_text import text_fields, _characters
from .position_style import dimensions


def _control(node, css, extra):
    tag, attrs = node["tag"], node["attrs"]
    if "content" in node or "text" in node and tag != "legend":
        raise ValueError("unexpected control text")
    if tag == "select":
        extra.update(choice_em=16, choice_multiple="multiple" in attrs)
        if node["children"]:
            label, = node["children"]
            if label["tag"] != "option" or label["children"] or label["style"]:
                raise ValueError("unsupported option")
            extra.update(_characters("choice_char_", label["text"]))
    elif tag in ("input", "textarea"):
        if node["children"] or node.get("text"):
            raise ValueError("unexpected input text")
        if attrs.get("type") == "button":
            extra["empty_button_em"] = 16
        else:
            info = dict(node, attrs={"type": "text", **attrs}, text="")
            sizes = form(extra, info, {"font-size": "16px", "font-family": "Arial", **css}, False)
            css = {k: v for k, v in sizes.items() if k not in ("font-size", "font-family")}
    elif tag == "legend":
        extra.update(text_fields(dict(node, default_family="Times New Roman"), {}))
    elif tag not in ("fieldset", "div"):
        raise ValueError("unexpected form descendant")
    return css


def box(node, *, root=False):
    css, extra = dict(node["style"]), {}
    for key in tuple(css):
        if key.startswith("-webkit-") and css.get(key[8:]) == css[key]:
            del css[key]
    css = _control(node, css, extra)
    if (ratio := css.pop("aspect-ratio", None)):
        extra["ratio"] = float(ratio)
    if css.get("border") == "solid":
        css["border"] = "3px solid black"
    if css.get("border") == "none":
        del css["border"]
    for axis in ("x", "y"):
        if (mode := css.pop("overflow-" + axis, None)):
            if mode not in ("hidden", "scroll"):
                raise ValueError("unsupported scroll host")
            extra["scrollable_" + axis] = True
            extra["clip_overflow"] = True
    other = {k: css.pop(k) for k in ("visibility", "box-sizing") if k in css}
    result, _ = dimensions(css, child=not root)
    result.update(extra)
    if css.get("display") == "flex":
        other["display"] = "flex"
        result["flex"] = True
    for key, value in other.items():
        result["style"] += ";" + key + ":" + value
    if node["children"] and node["tag"] != "select":
        result["children"] = [box(c) for c in node["children"]]
    return result


def panel(node, width):
    result = box(node, root=True)
    if result.get("flex"):
        result["available_width"] = width
    elif node["tag"] == "div":
        result.update(flow_root=True, block_host=True)
        result.setdefault("width", width - result.get("border_left", 0) - result.get("border_right", 0))
    return result


def skin(node):
    keys = ("background", "background-color", "border", "visibility", "margin")
    return [node["tag"], node["attrs"].get("type"), "multiple" in node["attrs"],
            node.get("text"), [node["style"].get(k) for k in keys], [skin(c) for c in node["children"]]]
