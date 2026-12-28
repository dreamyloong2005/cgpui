"""Scrollable area and initial physical corners of the independent border controls."""
from .flow_overflow_boxes import border, native, panels, ranges
from .panel_colors import color
from .position_style import px


def _reverse(css):
    flow, *wrap = css.get("flex-flow", "row").split()
    if flow not in ("row", "row-reverse", "column", "column-reverse") or wrap not in ([], ["wrap"], ["wrap-reverse"]):
        raise ValueError("unknown control axes")
    main, cross = flow.endswith("-reverse"), wrap == ["wrap-reverse"]
    x, y = (main, cross) if flow.startswith("row") else (cross, main)
    return x != (css.get("direction") == "rtl"), y


def _groups(test, control):
    for a, b in zip(test.roots, control.roots, strict=True):
        if (a["style"] != b["style"] or a["style"].keys() - {"clear", "margin", "direction", "flex"} or
                "text" in a or "text" in b):
            raise ValueError("different float sets")
        for item, ref in zip(a["children"], b["children"], strict=True):
            css, other = item["style"], ref["style"]
            if (any(css.get(k) != other.get(k) for k in ("margin", "float", "background", "display"))
                    or css["display"] != "flex" or border(css) != border(other)):
                raise ValueError("different panel decorations")
            padding = px(other.get("padding", "0"))
            size = [px(other[k]) + 2 * padding for k in ("width", "height")]
            yield item, ref, size, border(other)[0]


def _strips(test, control):
    for item, ref, size, edge in _groups(test, control):
        child, = item["children"]
        solid, = ref["children"]
        css, other = child["style"], solid["style"]
        if (child["children"] or solid["children"] or css["background"] != other["background"] or
                solid.get("text") or other.keys() - {"flex", "width", "height", "background", "border", "direction"}
                or other["flex"] != "none" or item["style"]["overflow"] != ref["style"]["overflow"] or
                ref["style"]["overflow"] != "scroll" or ref["style"].keys() - {
                    "display", "border", "border-color", "background", "direction", "margin", "float",
                    "flex", "width", "height", "flex-flow", "overflow"}):
            raise ValueError("unsupported scroll control")
        background = ref["style"]["background"]
        pad, color = border(other)
        stroke, actual = border(css)
        if color != background or actual not in ("transparent", background):
            raise ValueError("mismatched border paint")
        # The control's solid border is indistinguishable from the viewport.
        # Transparent edges instead show the item's own background.
        delta = pad - (stroke if actual == background else 0)
        reverse = _reverse(ref["style"])
        total = [px(other[k]) + 2 * pad for k in ("width", "height")]
        pos = [edge + delta + (c - n if r else 0) for c, n, r in zip(size, total, reverse)]
        rect = [*pos, *(n - 2 * delta for n in total)]
        box = native(item)
        frames = [[0, 0, *(c + 2 * edge for c in size)], rect]
        yield box, frames, ranges(box, size, edge, list(map(max, size, total)), reverse)


def collect(test, control, empty):
    if not empty:
        from .overflow_ink_control import attach
        checks = panels(_strips(test, control))
        attach(checks[0], ((a, b) for a, b, _, _ in _groups(test, control)), area=True)
        return checks
    checks = []
    for item, ref, size, edge in _groups(test, control):
        if (ref["children"] or ref.get("text") or item["style"]["overflow"] != "auto" or
                ref["style"].keys() - {"display", "width", "height", "padding", "background", "margin", "float"}
                or any(v["children"] or "background" in v["style"] or "border" in v["style"]
                       for v in item["children"])):
            raise ValueError("not an empty painted control")
        if edge or item.get("text") or any(v.get("text") for v in item["children"]):
            raise ValueError("unexpected scrollport decoration")
        box = dict(native(item), image_background=color(item["style"]["background"]))
        check = ranges(box, size, edge, size, (False, False))
        check.update(paint_scroll=True, scroll_control=dict(size=size, fill=color(ref["style"]["background"])))
        checks.append(check)
    return checks
