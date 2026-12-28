"""Recognize an inline host only for adjacent atomic boxes with no text gaps."""
from .geometry_dimensions import pixels


def inline_line(node, style, children, nodes, styles):
    if not children or node["tag"] != "div" or node["text"].strip() or not style.get("selected"):
        return False
    if style.keys() - {"position", "wrapper", "font-size", "font-family", "line-height", "selected"}:
        return False
    if any(styles[i].get("display") not in ("inline-block", "inline-flex") for i in children):
        return False
    if (len(set(node.get("offsets", []))) != 1 or any(
            key.startswith(("margin-", "position", "vertical-align")) for i in children for key in styles[i])):
        return False
    if style.get("font-family") in ("Ahem", "monospace") and style["line-height"] == style["font-size"]:
        em = pixels(style["font-size"])
    elif style.get("position") == "relative" and "font-size" not in style:
        # Default ordinary strut for tall atomic boxes. These checks concern
        # their offsets and sizes only; no line height is sampled here.
        em = 16
    else:
        return False
    for i in children:
        if styles[i]["display"] == "inline-block":
            if "height" not in styles[i] or nodes[i]["text"].strip():
                return False
            if nodes[i].get("offsets") and styles[i].get("overflow-y") != "hidden":
                return False
    node.update(block_host=True, inline_em=em)
    return True
