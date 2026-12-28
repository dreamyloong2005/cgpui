"""Translate only the authored test declarations, never reference sizes."""
import re

from .reference_css import COLORS

_COLORS = dict(COLORS, none=None, cornflowerblue=0x6495ed, purple=0x800080)
_CONTAINER = {"display", "gap", "column-gap", "row-gap", "flex-wrap",
              "flex-direction", "flex-line-count"}
_SIDES = ("left", "right", "top", "bottom")


def px(value):
    if not re.fullmatch(r"-?\d+px", value):
        raise ValueError(f"not a pixel length: {value}")
    return int(value[:-2])


def border(value):
    if not value.startswith("solid "):
        raise ValueError("expected solid border")
    return px(value[6:])


def _box(props, *, root=False, variable=None, painted=True):
    box, css = {}, []
    for key, value in props.items():
        if key in (_CONTAINER if root else {"flex-grow", "flex-shrink", "-webkit-box-flex"}):
            css.append(f"{key}: {value};")
        elif not root and (key, value) == ("writing-mode", "vertical-rl"):
            css.append(f"{key}: {value};")
        elif not root and (key, value) == ("line-height", "0"):
            continue  # No text strut in the supported inline-block group.
        elif key == "background" or (root and (key, value) == ("overflow", "clip")):
            continue
        elif key == "aspect-ratio" and not root and value == "1":
            box["ratio"] = 1
        elif root and key in {"width", "height"} and value == "min-content":
            box[key + "_min_content"] = True
        elif key in {"width", "height"} and re.fullmatch(r"\d+%", value):
            box[key + "_percent"] = int(value[:-1])
        elif key in {"width", "height", "max-width", "min-width", "margin-left", "margin-right"}:
            box[key.replace("-", "_")] = px(variable if value == "var(--width)" else value)
        elif root and key in {"border", "padding", "margin"}:
            length = border(value) if key == "border" else px(value)
            box.update({key + "_" + side: length for side in _SIDES})
        elif not painted and key in {"outline", "outline-offset", "--width"}:
            continue  # No paint assertion in the width harness or crash probe.
        else:
            raise ValueError("unsupported balance declaration: " + key)
    box["style"] = " ".join(css)
    return box


def native(root, body, painted):
    style, children = root["style"], root["children"]
    if style.get("display") not in {"flex", "inline-flex", "-webkit-box"}:
        raise ValueError("unexpected balance display")
    if body.keys() - {"width", "height", "border"}:
        raise ValueError("unsupported containing block")
    box = _box(style, root=True, painted=painted)
    # 800px WPT viewport less the UA's body margins; max-content bodies
    # give the inner flexbox indefinite inline space instead.
    if body.get("width") != "max-content":
        box["available_width"] = px(body.get("width", "784px"))
    if "height" in body:
        box["available_height"] = px(body["height"])
    box["children"] = []
    for node in children:
        child = _box(node["style"], variable=style.get("--width"), painted=painted)
        if "inline" in node:
            child["children"] = [dict(inline_block=True, width=px(n["style"]["width"]),
                                      height=px(n["style"]["height"])) for n in node["inline"]]
        box["children"].append(child)
    return box


def appearance(root, body):
    style = root["style"]
    colors = [_COLORS[style.get("background", "none")]]
    for child in root["children"]:
        colors.append(_COLORS[child["style"].get("background", "none")])
        colors.extend([None] * len(child.get("inline", [])))
    return dict(body=body, border=border(style.get("border", "solid 0px")),
                clip=style.get("overflow") == "clip", colors=colors)


def _edges(width, height, size, x=0, y=0):
    if size:
        if min(width, height) < size * 2:
            raise ValueError("invalid frame border")
        yield [x, y, width, size, 0]
        yield [x, y + height - size, width, size, 0]
        yield [x, y, size, height, 0]
        yield [x + width - size, y, size, height, 0]


def paint(layer, frames, draws=None):
    """Project actual border boxes onto the caption-relative RGB surface."""
    body, colors = layer["body"], layer["colors"]
    x, y, w, h = frames[0]
    if x or y or len(frames) != len(colors):
        raise ValueError("invalid balance root or missing frames")
    b = border(body.get("border", "solid 0px"))
    bw = px(body["width"]) if body.get("width") not in (None, "max-content") else w
    bh = px(body["height"]) if "height" in body else h
    ink = list(_edges(bw + 2*b, bh + 2*b, b))
    if draws is not None:
        return ink + [[x+b, y+b, width, height, rgb] for x, y, width, height, rgb in draws]
    for i, ((x, y, width, height), fill) in enumerate(zip(frames, colors, strict=True)):
        if fill is not None:
            if i and layer["clip"]:
                width = max(0, min(x + width, w) - max(x, 0))
                height = max(0, min(y + height, h) - max(y, 0))
                x, y = max(0, x), max(0, y)
            if width and height:
                ink.append([b + x, b + y, width, height, fill])
        if i == 0:
            ink.extend(_edges(w, h, layer["border"], b, b))
    return ink
