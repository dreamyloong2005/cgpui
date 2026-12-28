"""Project authored panel geometry and paint separately; no image-derived sizes."""
import re

from .reference_css import COLORS

SIDES = ("top", "right", "bottom", "left")
PALETTE = COLORS | dict(teal=0x008080, purple=0x800080, lightblue=0xadd8e6,
                        salmon=0xfa8072, pink=0xffc0cb, tan=0xd2b48c,
                        cyan=0x00ffff, magenta=0xff00ff, fuchsia=0xff00ff, grey=0x808080, limegreen=0x32cd32)
FLEX = {"flex-direction", "flex-flow", "flex-wrap", "flex", "flex-grow", "flex-shrink", "flex-basis", "order",
        "direction", "writing-mode", "align-self", "align-items", "align-content", "justify-content",
        "justify-self"}


def px(text):
    if not re.fullmatch(r"0|-?\d+px", text):
        raise ValueError("expected integral px or zero: " + text)
    return int(text.removesuffix("px"))


def edges(style, key, auto=False):
    parts = style.get(key, "0").split()
    if len(parts) == 3:
        parts.append(parts[1])
    if len(parts) not in (1, 2, 4):
        raise ValueError("unexpected edge shorthand")
    result = {}
    for side, value in zip(SIDES, parts * (4 // len(parts)), strict=True):
        v = style.get(key + "-" + side, value)
        result[key + "_" + side] = "auto" if auto and v == "auto" else px(v)
    return result


def _border(value):
    parts = value.split()
    if len(parts) == 2:
        parts.insert(0, None)  # 'solid white' with individually specified widths
    width, kind, color = parts
    if kind not in ("solid", "dotted"):
        raise ValueError("unsupported border style")
    return width, kind, PALETTE[color]


def _visual(style, box):
    fill = PALETTE[style.get("background", style.get("background-color", "transparent"))]
    borders = {}
    for side in SIDES:
        key = "border-" + side
        if key not in style and "border" not in style:
            continue
        width, kind, color = _border(style.get(key, style.get("border")))
        width = px(style.get(key + "-width", width))
        box["border_" + side] = width
        borders[side] = [width, kind, color]
    return dict(fill=fill, borders=borders)


def dimensions(style, *, child=False):
    valid = {"display", "position", "width", "height", "inline-size", "block-size", "background",
             "background-color", "margin", "padding", "border", "vertical-align", "float", "clear",
             "min-width", "min-height", "max-width", "max-height", *SIDES, *FLEX}
    for side in SIDES:
        valid.update((f"border-{side}", f"border-{side}-width", f"padding-{side}", f"margin-{side}"))
    if missing := style.keys() - valid:
        raise ValueError(f"unsupported positioning property: {sorted(missing)}")
    if style.get("vertical-align") not in (None, "top"):
        raise ValueError("unsupported vertical alignment")
    box = {}
    for prop, value in style.items():
        if prop in ("width", "height", "min-width", "min-height", "max-width", "max-height"):
            key = prop.replace("-", "_")
            if value.endswith("%"):
                box[key + "_percent"] = int(value[:-1])
            else:
                box[key] = px(value)
    if "inline-size" in style or "block-size" in style:
        if style.get("writing-mode") != "vertical-lr" or box:
            raise ValueError("unsupported logical dimension")
        box.update(height=px(style["inline-size"]), width=px(style["block-size"]))
    if child and style.get("position") == "absolute":
        box["absolute"] = True
        box.update({side: px(style[side]) for side in SIDES if side in style})
    elif child and ("position" in style or style.keys() & set(SIDES)):
        raise ValueError("unsupported item inset")
    if child:
        box.update(edges(style, "margin", auto=True))
    box.update(edges(style, "padding"))
    css = {key: val for key, val in style.items() if key in FLEX}
    if style.get("display") == "inline flex":
        css["display"] = "inline-flex"
    box["style"] = ";".join(f"{key}:{val}" for key, val in css.items())
    return box, _visual(style, box)
