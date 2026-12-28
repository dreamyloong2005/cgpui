"""CSS computed styles -> native Style + Grid declarations, without any used sizes."""
import re

from .box_lengths import external_limit, linear_size, px

SIDES = {"width": ("left", "right"), "height": ("top", "bottom")}
GRID = {"grid-template-columns", "grid-template-rows", "grid-template-areas",
        "grid-auto-flow", "grid-auto-columns", "grid-auto-rows", "display",
        "writing-mode", "direction", "text-orientation", "align-items", "justify-items",
        "align-content", "justify-content", "row-gap", "column-gap",
        "min-inline-size", "min-block-size", "max-inline-size", "max-block-size"}
ITEM = {"grid-row-start", "grid-row-end", "grid-column-start", "grid-column-end",
        "align-self", "justify-self", "order", "aspect-ratio"}


def declarations(style, fields):
    return ";".join(k + ":" + v for k, v in style.items() if k in fields)


def _fixed_tracks(style, parent, axis):
    # An omitted explicit list leaves only implicit tracks. If the item
    # is pinned, it may instead occupy a single fixed explicit track.
    fixed = r"\d+px(?: \d+px)*"
    explicit = parent.get("grid-template-" + axis + "s")
    implicit = parent.get("grid-auto-" + axis + "s")
    if explicit and not re.fullmatch(fixed, explicit):
        return False
    if implicit and re.fullmatch(fixed, implicit):
        return True
    start = style.get("grid-" + axis + "-start", "")
    return bool(explicit and start.isdecimal() and 1 <= int(start) <= len(explicit.split())
                and "grid-" + axis + "-end" not in style)


def fixed_item_label(text, style, parent):
    # Only box metrics are tested. A single short identifier cannot
    # influence a fixed box or a stretched item in two fixed tracks.
    if not re.fullmatch(r"[a-zA-Z][\w-]*", text.strip()) or "font-family" in style:
        return False
    if any(k in style for k in ("position", "aspect-ratio", "white-space")):
        return False
    # Intrinsic limits can change even a fixed-size item.
    if any(style.get(prefix + axis) in ("min-content", "max-content", "fit-content")
           for axis in SIDES for prefix in ("", "min-", "max-")):
        return False
    alignment = [style.get(axis + "-self", parent.get(axis + "-items", "normal"))
                 for axis in ("justify", "align")]
    if any("baseline" in value for value in alignment):
        return False
    if all(re.fullmatch(r"\d+px", style.get(axis, "")) for axis in SIDES):
        return True
    if any(k.startswith("margin-") and v == "auto" for k, v in style.items()):
        return False
    return (all(value in ("stretch", "normal") for value in alignment) and
            all(_fixed_tracks(style, parent, axis) for axis in ("column", "row")))


def text_run(text, style):
    if style.get("font-family", "").lower() != "ahem" or "white-space" in style:
        raise ValueError("text requires other font or white-space metrics")
    size = px(style.get("font-size", "16px"))
    if "line-height" not in style:
        raise ValueError("normal line height needs font metrics")
    height = px(style["line-height"])
    words = []
    longest = maximum = 0
    for line in text.split("\0"):
        lengths = [size * len(w) for w in line.split()]
        longest = max([longest, *lengths])
        maximum = max(maximum, sum(lengths) + size * max(0, len(lengths) - 1))
        if words:
            words.append(-2)  # forced break
        words.extend(lengths)
    return dict(min_content=longest, max_content=maximum, space_width=size, line_height=height,
                vertical="writing-mode" in style, vertical_rl=style.get("writing-mode") == "vertical-rl",
                sideways=style.get("text-orientation") == "sideways",
                **{f"word_{n}": w for n, w in enumerate(words)})


def dimensions(style, root=False):
    if (root and "aspect-ratio" in style) or any(k in style for k in ("transform", "zoom")):
        raise ValueError("aspect ratio, transform or zoom requires host box support")
    if style.get("overflow-x") in {"auto", "scroll"} or style.get("overflow-y") in {"auto", "scroll"}:
        raise ValueError("scrollable box")
    if style.get("position") in {"sticky", "fixed"}:
        raise ValueError("sticky or fixed positioning")
    box = {}
    if style.get("overflow-x") == "hidden":
        box["hidden"] = True
    if not root:
        box["declarations"] = declarations(style, ITEM)
        for axis in ("x", "y"):
            if "overflow-" + axis in style:
                box["scrollable_" + axis] = style["overflow-" + axis] in ("hidden", "auto", "scroll")
        if style.get("position") == "absolute":
            box["absolute"] = True
    for axis, sides in SIDES.items():
        margins = decorations = borders = 0
        for side in sides:
            if side in style and not root and "position" in style:
                inset = style[side]
                if "%" in inset or linear_size(inset):
                    box["declarations"] += f";{side}:{inset}"
                else:
                    box[side] = px(inset)
            margin = style.get("margin-" + side, "0px")
            if not root and margin == "auto":
                box["declarations"] += f";margin-{side}:auto"
            elif not root and "%" in margin:
                box["declarations"] += f";margin-{side}:{margin}"
            elif not root and margin != "0px":
                margins += px(margin)
                box["margin_" + side] = px(margin)
            border = px(style.get("border-" + side + "-width", "0px"))
            borders += border
            padding_css = style.get("padding-" + side, "0px")
            if not root and "%" in padding_css and not border:
                box["declarations"] += f";padding-{side}:{padding_css}"
                padding_css = "0px"
            padding = px(padding_css)
            decorations += padding + border
            # Style padding participates in native outer size. Root borders
            # are outside the offsetParent origin; restore them for offsetWidth.
            if padding or (border and not root):
                box["padding_" + side] = padding if root else padding + border
        border_box = style.get("box-sizing") == "border-box"
        for prefix in ("min-", "max-", ""):
            prop = prefix + axis
            if prop not in style:
                continue
            css = style[prop]
            if not prefix and css.endswith("%"):
                if border_box and decorations:
                    raise ValueError("decorated percentage border box")
                box[prop + "_percent"] = float(css[:-1])
            elif not prefix and css in ("min-content", "max-content", "fit-content") and root:
                continue  # Forward logical keywords in template(), not as lengths.
            # A content-box limit cannot be converted to an outer size
            # until percentage padding and margins have a definite basis.
            elif (not root and prefix and not border_box and css.endswith("px")
                  and any("%" in style.get(kind + side, "")
                          for side in sides for kind in ("margin-", "padding-"))):
                box["declarations"] += f";{prop}:{css}"
            elif (not root and ((prefix and css.endswith("%")) or linear_size(css))
                  and not (border_box and decorations)):
                box["declarations"] = ";".join(filter(None, [box["declarations"], f"{prop}:{css}"]))
            elif not root and ((prefix == "min-" and css in ("min-content", "max-content")) or
                               (prefix != "min-" and css in ("min-content", "max-content",
                                                             "fit-content", "stretch"))):
                # Native Grid measures after resolving the opposite axis and
                # includes margin, border and padding in the outer limits.
                box["declarations"] = ";".join(filter(None, [box["declarations"], f"{prop}:{css}"]))
            else:
                value = max(0, px(css) - (decorations if border_box else 0))
                if prefix:
                    value += margins + decorations - (borders if root else 0)
                box[prop.replace("-", "_")] = value
    return box


def inline_axis(style):
    return "height" if style.get("writing-mode", "horizontal-tb") != "horizontal-tb" else "width"


def template(style):
    css = declarations(style, GRID)
    for axis in SIDES:
        logical = "inline-size" if axis == inline_axis(style) else "block-size"
        size = style.get(axis, style.get(logical))
        if size in ("min-content", "max-content", "fit-content"):
            css += ";" + logical + ":" + size
    return css


def root_limits(style, parent):
    # Resolve only against a definite, unambiguous external content box.
    # The native grid still does the min/max clamping and repeat counting.
    result = dict(style)
    for axis in SIDES:
        for prop in ("min-" + axis, "max-" + axis, axis):
            value = style.get(prop, "")
            if not linear_size(value) and (prop == axis or not value.endswith("%")):
                continue
            if (axis not in parent or parent.get("display", "block") != "block" or
                    any(k in parent for k in ("box-sizing", "min-" + axis, "max-" + axis,
                                               "transform", "writing-mode")) or
                    style.get("position") == "absolute"):
                raise ValueError("indefinite percentage grid limit")
            limit = external_limit(value, px(parent[axis]))
            result[prop] = f"{limit:.9f}px"
    return result


def root_box(style, parent):
    box = dimensions(root_limits(style, parent), True)
    if "font-size" in style:
        box["em"] = px(style["font-size"])
    absolute = style.get("position") == "absolute"
    shrink = absolute or "float" in style or style["display"] in ("inline-grid", "inline-grid-lanes")
    for axis, sides in SIDES.items():
        if axis in box:
            continue
        parent_size = parent.get(axis)
        basis = px(parent_size) if parent_size else (784 if axis == "width" else None)
        if basis is not None and axis + "_percent" in box:
            box[axis] = basis * box.pop(axis + "_percent") / 100
        elif basis is not None and axis not in style and (
                (absolute and all(side in style for side in sides)) or
                (not shrink and axis == inline_axis(style) == inline_axis(parent))):
            # Normal-flow fill-available size, minus authored non-content edges.
            for side in sides:
                if absolute:
                    basis -= px(style[side])
                for key in ("margin-" + side, "border-" + side + "-width", "padding-" + side):
                    if style.get(key, "auto") != "auto":
                        basis -= px(style[key])
            box[axis] = max(0, basis)
        elif basis is not None and shrink and axis == "width":
            box["available_width"] = basis
    return box
