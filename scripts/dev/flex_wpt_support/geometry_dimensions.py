"""Resolve only authored dimensions, edge units and intrinsic sizing keywords."""
import math
import re

EDGES = ("left", "right", "top", "bottom")


def pixels(value):
    if not re.fullmatch(r"-?(?:\d*\.)?\d+px", value):
        raise ValueError(f"non-pixel dimension {value}")
    n = float(value[:-2])
    if not math.isfinite(n):
        raise ValueError("nonfinite dimension")
    return n


def size_field(out, key, value):
    if (value in ("min-content", "max-content") or value == "fit-content" and not key.startswith("max_")
            or key in ("width", "height") and value == "stretch"):
        out[key + "_" + value.replace("-", "_")] = True
    elif value.endswith("%") and re.fullmatch(r"-?(?:\d*\.)?\d+%", value):
        out[key + "_percent"] = float(value[:-1])
    elif value not in ("auto", "none"):
        out[key] = pixels(value)


def edge_fields(box, style):
    for side in EDGES:
        border = f"border-{side}-width"
        if border in style:
            box["border_" + side] = pixels(style[border])
        for group in ("margin", "padding"):
            name = group + "-" + side
            if name in style:
                value = style[name]
                key = group + "_" + side
                if re.fullmatch(r"-?(?:\d*\.)?\d+%", value):
                    box[f"{group}_percent_{side}"] = float(value[:-1])
                elif calc := re.fullmatch(r"calc\((-?[\d.]+)% ([+-]) ([\d.]+)px\)", value):
                    box[f"{group}_percent_{side}"] = float(calc[1])
                    box[f"{group}_pixels_{side}"] = float(calc[2] + calc[3])
                else:
                    box[key] = "auto" if value == "auto" and group == "margin" else pixels(value)
        if side in style and "position" in style:
            if style["position"] == "relative":
                if re.fullmatch(r"-?(?:\d*\.)?\d+%", style[side]):
                    box["relative_percent_" + side] = float(style[side][:-1])
                else:
                    box["relative_" + side] = pixels(style[side])
            elif re.fullmatch(r"-?(?:\d*\.)?\d+%", style[side]):
                box["inset_percent_" + side] = float(style[side][:-1])
            else:
                box[side] = pixels(style[side])
