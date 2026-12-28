"""Caption-relative solid-rectangle rendering, with a white backing surface."""
from math import floor, isfinite

WIDTH, HEIGHT = 800, 600


def background(x, y, w, h, fill):
    if fill is None:
        return
    if isinstance(fill, int):
        yield [x, y, w, h, fill]
        return
    horizontal = fill["axis"] == "right"
    extent = w if horizontal else h
    if extent > max(WIDTH, HEIGHT):
        raise ValueError("oversized gradient")
    offset = 0
    while offset < extent:
        for start, end, color in fill["bands"]:
            first, last = offset + start, offset + end
            if first >= extent:
                return
            length = min(last, extent) - first
            if horizontal:
                yield [x + first, y, length, h, color]
            else:
                yield [x, y + first, w, length, color]
        offset += fill["bands"][-1][1]
        if not fill["repeat"] and offset < extent:
            raise ValueError("gradient size changed")


def _flex(layer, results, y):
    colors = layer["colors"]
    frames = results[layer["index"]]
    if len(frames) != len(colors):
        raise ValueError("expected one native frame per flex container and direct child")
    ink = []
    ordered_items = []
    for index, ((x, top, w, h), fill) in enumerate(zip(frames, colors, strict=True)):
        if not all(map(isfinite, (x, top, w, h))) or min(w, h) < 0:
            raise ValueError("invalid native frame")
        if index and layer.get("ordered"):
            # This adapter receives geometry, not the renderer's stacking
            # order. Only non-overlapping order reftests can be proven.
            if any(x < r and l < x + w and top < b and t < top + h for l, t, r, b in ordered_items):
                raise ValueError("order-dependent overlap needs a native paint stream")
            ordered_items.append((x, top, x + w, top + h))
        ink.extend(background(x, y + top, w, h, fill))
        if not index and "border" in layer:
            width, rgb, sides = layer["border"]
            if width > w or (len(sides) > 1 and width * 2 > min(w, h)):
                raise ValueError("border exceeds native border box")
            edges = {"left": [x, y + top, width, h, rgb], "right": [x + w - width, y + top, width, h, rgb],
                     "top": [x, y + top, w, width, rgb], "bottom": [x, y + top + h - width, w, width, rgb]}
            ink.extend(edges[side] for side in sides)
    return frames[0][3], ink


def compose(case, results, draws=None):
    def flex(layer, y):
        if draws is None:
            return _flex(layer, results, y)
        i = layer["index"]
        return results[i][0][3], [[x, y+v, w, h, rgb] for x, v, w, h, rgb in draws[i]]

    if len(results) != len(case["boxes"]):
        raise ValueError("missing or extra native container")
    y, ink = 0, []
    for layer in case["layers"]:
        if "strip" in layer:
            ink.extend([x, y + top, w, h, color] for x, top, w, h, color in layer["strip"])
        elif "index" in layer:
            advance, rects = flex(layer, y)
            ink.extend(rects)
            y += advance
        else:
            y += layer.get("margin_top", 0)
            x = layer.get("margin_left", 0)
            if layer.get("fill") is not None:
                ink.append([x, y + layer.get("top", 0), layer["width"], layer["height"], layer["fill"]])
            if "child" in layer:
                ink.extend(flex(layer["child"], y)[1])
            y += layer["height"]
    return ink


def raster(rectangles, height=HEIGHT):
    if not HEIGHT <= height <= 2048:
        raise ValueError("invalid diagram height")
    return raster_region(rectangles, WIDTH, height)


def raster_region(rectangles, width, height):
    if not 1 <= width <= 2048 or not 1 <= height <= 2048:
        raise ValueError("invalid region size")
    image = bytearray(b"\xff" * (3 * width * height))
    for x, y, w, h, rgb in rectangles:
        if not isinstance(rgb, int) or not 0 <= rgb <= 0xFFFFFF:
            raise ValueError("invalid solid color")
        # Snap both *edges*, not the width; adjacent subpixel boxes must
        # share an edge. Never discard overflow outside the reference square.
        left, top, right, bottom = (floor(v + .5) for v in (x, y, x + w, y + h))
        if not (0 <= left <= right <= width and 0 <= top <= bottom <= height):
            raise ValueError("rectangle exceeds the diagram surface")
        span = rgb.to_bytes(3, "big") * (right - left)
        for row in range(top, bottom):
            start = 3 * (row * width + left)
            image[start:start + len(span)] = span
    return image


def compare(case, results):
    try:
        return compare_ink(case, compose(case, results))
    except (TypeError, ValueError, OverflowError) as exc:
        return dict(status="failed", actual=results, reason=str(exc))


def compare_ink(case, actual, height=HEIGHT):
    try:
        a, b = raster(actual, height), raster(case["expected"], height)
    except (TypeError, ValueError, OverflowError) as exc:
        return dict(status="failed", actual=actual, reason=str(exc))
    count, peak, first = 0, 0, None
    if a != b:
        for offset in range(0, len(a), 3):
            if a[offset:offset + 3] != b[offset:offset + 3]:
                if not count:
                    first = [offset // 3 % WIDTH, offset // 3 // WIDTH]
                count += 1
                peak = max(peak, *(abs(a[i] - b[i]) for i in range(offset, offset + 3)))
    (min_delta, max_delta), (min_count, max_count) = case.get("fuzzy") or [[0, 0], [0, 0]]
    ok = min_delta <= peak <= max_delta and min_count <= count <= max_count
    return dict(status="passed" if ok else "failed", actual=actual, differing_pixels=count,
                max_difference=peak, first_difference=first)
