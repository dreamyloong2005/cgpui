"""Derive the visible placement from clear, inline-block, BFC and table controls."""
from .position_style import px, edges


def _width(css, basis, auto):
    if "width" not in css:
        return auto
    value = css["width"]
    return int(value[:-1]) * basis / 100 if value.endswith("%") else px(value)


def _control(source, one, two):
    page, floats, panel, line = (source[k] for k in ("width", "floats", "block", "line"))
    if (floats.get("margin", "0") != "0" or panel.keys() - {"display", "width", "margin", "margin-left",
            "background", "clear", "overflow", "white-space", "table-layout", "padding"} or
            line.keys() - {"margin", "clear", "border", "height", "display", "background"} or
            panel.get("margin", "0") != "0"):
        raise ValueError("unmodeled block reference")
    pad = edges(floats, "padding")
    width = _width(floats, page, one[2]) + pad["padding_left"] + pad["padding_right"]
    height = one[3] + pad["padding_top"] + pad["padding_bottom"]
    if one[2] > width:
        raise ValueError("reference float would wrap")
    cleared = panel.get("clear") == "both"
    table = panel.get("display") == "table"
    if cleared:
        if line.get("display") != "inline-block":
            raise ValueError("not an atomic inline control")
        x, y = 0, height
    else:
        if table:
            if panel.get("table-layout") != "fixed" or panel.get("white-space") != "nowrap":
                raise ValueError("not a fixed one-line table")
        elif panel.get("overflow") != "hidden":
            raise ValueError("not an independent formatting context")
        x, y = max(width, px(panel.get("margin-left", "0"))), 0
    p, m = edges(panel, "padding"), edges(line, "margin")
    sides = p["padding_left"] + p["padding_right"]
    w = _width(panel, page, page - x - sides)
    border = 0
    if "border" in line:
        thickness, style, color = line["border"].split()
        if (style, color) != ("solid", "transparent"):
            raise ValueError("unexpected control border")
        border = px(thickness)
    if not table and two[2] + m["margin_left"] + m["margin_right"] + 2 * border > w:
        raise ValueError("control would need text wrapping")
    h = px(line["height"]) if "height" in line else two[3]
    dx, dy = p["padding_left"] + m["margin_left"], p["padding_top"] + m["margin_top"]
    outer = h + 2 * border + dy + m["margin_bottom"] + p["padding_bottom"]
    return [[0, 0, page, max(height, y + outer)], [0, 0, width, height], [x, y, w + sides, outer],
            [x + dx, y + dy, two[2] + 2 * border, h + 2 * border]]


def compare(case, results):
    if case["comparison"] == "float-viewport":
        ((body, block, label), (probe,)) = results
        width = probe[2] if case["floated"] else body[2]
        ok = (min(probe[2:]) > 0 and all(v[1] + v[3] + 8 <= 0 for v in (label, block)) and
              block[2] == width and label[2:] == probe[2:])
        return dict(status="passed" if ok else "failed", actual=results)
    frames, (one,), (two,) = results
    expected = _control(case["expected"], one, two)
    ok = len(frames) == len(expected) and min(*one[2:], *two[2:]) > 0 and all(
        abs(x - y) < .001 for a, b in zip(frames, expected) for x, y in zip(a, b))
    return dict(status="passed" if ok else "failed", actual=frames, control=expected)
