"""Geometry of reference inline-blocks and explicitly top-aligned Ahem columns."""
from .position_style import px


def inline(plan, measurements):
    css = plan["css"]
    (style, cells), = plan["groups"]
    vertical = plan["split"] or style.get("vertical-align") == "top" and "margin-top" in style
    items = []
    for index, cell in cells:
        base, w, h = next(measurements)
        if not base or cell.keys() - {"display", "font-size", "line-height", "width", "height",
                                     "vertical-align", "float"}:
            raise ValueError("unexpected inline glyph geometry")
        if cell.get("float") == "left" or cell.get("display") is None:
            vertical = True
        items.append((index, cell, base, w, h))
    if not items:
        raise ValueError("no reference glyphs")
    aligned = [b for _, cell, b, _, _ in items if cell.get("vertical-align") != "top" and "float" not in cell]
    base = max(aligned, default=items[0][2])
    x = y = width = height = 0
    positions = {}
    for index, cell, b, w, h in items:
        top = y if vertical or cell.get("vertical-align") == "top" else base - b
        positions[index] = [x, top]
        if "width" in cell:
            w = px(cell["width"])
        if "height" in cell:
            h = px(cell["height"])
        width, height = max(width, x + w), max(height, top + h)
        if vertical:
            y += h
        else:
            x += w
    if "height" in css:
        height = px(css["height"]) + px(css.get("padding-bottom", "0"))
    if "width" in css:
        width = px(css["width"]) + px(css.get("padding-right", "0"))
    return [width, height, base, positions]


def row_geometry(cells, parent, measurements):
    items = []
    above = below = height = x = 0
    for index, css in cells:
        base, _, h = next(measurements)
        if not base:
            raise ValueError("missing reference baseline")
        edge = px(css.get("border", "0").split()[0])
        top = px(css.get("padding-top", "0")) + edge
        bottom = px(css.get("padding-bottom", "0")) + edge
        mt, mb = (px(css.get("margin-" + side, "0")) for side in ("top", "bottom"))
        w, h = px(css["width"]) + edge * 2, h + top + bottom
        align = css.get("align-self", parent.get("align-items", "stretch"))
        if align == "baseline":
            above, below = max(above, mt + top + base), max(below, h + mb - top - base)
        elif align != "stretch":
            raise ValueError("unexpected reference alignment")
        height = max(height, h + mt + mb)
        items.append((index, x, mt, mb, w, h, top + base, align))
        x += w
    height = max(height, above + below)
    positions = {}
    for index, left, mt, mb, w, h, baseline, align in items:
        y = above - baseline if align == "baseline" else mt
        positions[index] = [left, y, w, h if align == "baseline" else height - mt - mb]
    if x != px(parent["width"]):
        raise ValueError("non-full reference row")
    return x, height, above or items[0][6], positions


def centered(plan, measurements):
    css = plan["css"]
    if css.get("justify-content") != "center" or css["flex-direction"] not in ("column", "column-reverse"):
        raise ValueError("unmodeled inner rows")
    rows = [row_geometry(cells, style, measurements) for style, cells in plan["groups"]]
    if css["flex-direction"] == "column-reverse":
        rows.reverse()
    height = px(css["height"])
    y = (height - sum(row[1] for row in rows)) / 2
    first = y + rows[0][2]
    positions = {}
    for _, h, _, items in rows:
        for i, (x, top, w, size) in items.items():
            positions[i] = [x, y + top, w, size]
        y += h
    return [max(r[0] for r in rows), height, first, positions]
