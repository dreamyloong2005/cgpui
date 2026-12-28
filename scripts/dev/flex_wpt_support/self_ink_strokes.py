"""Same local UA pattern policy on native and independently placed edges."""
from .panel_surface import sides, tile


def brushes(items):
    for item in items:
        if item["fill"] >= 0:
            yield "R", item["fill"], "solid"
        if item["edge"] >= 0:
            if len(set(item["widths"])) == 1:
                yield "B", item["edge"], item["stroke"]
            elif item["stroke"] == "dotted" and min(item["widths"]) > 0:
                for direction in ("x", "y", "x", "y"):
                    yield "R", item["edge"], direction
            else:
                raise ValueError("unsupported panel edge")


def patterned(rect, rgb, style, edge=0):
    if edge:
        yield from sides(rect, [edge] * 4, rgb, style)
    elif style == "solid":
        yield from tile(rect, rgb)
    else:
        # Non-uniform dotted edges are emitted as four native rectangle
        # runs (top, right, bottom, left), with no overlapping corners.
        x, y, w, h = rect
        span, unit = (w, h) if style == "x" else (h, w)
        n = max(1, round((span/unit-1)/2))
        if n > 512:
            raise ValueError("excessive dotted stroke")
        for i in range(0, 2*n+1, 2):
            a, b = round(i*span/(2*n+1)), round((i+1)*span/(2*n+1))
            yield from tile([x+a, y, b-a, h] if style == "x" else [x, y+a, w, b-a], rgb)


def control(item, rect):
    if item["fill"] >= 0:
        yield from tile(rect, item["fill"])
    if item["edge"] < 0:
        return
    top, right, bottom, left = item["widths"]
    if top == right == bottom == left:
        yield from sides(rect, item["widths"], item["edge"], item["stroke"])
        return
    x, y, w, h = rect
    span = h-top-bottom
    if min(span, w-left-right) < 0 or item["stroke"] != "dotted":
        raise ValueError("unsupported dotted control")
    for side, axis in [([x, y, w, top], "x"), ([x+w-right, y+top, right, span], "y"),
                       ([x, y+h-bottom, w, bottom], "x"), ([x, y+top, left, span], "y")]:
        yield from patterned(side, item["edge"], axis)
