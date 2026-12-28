"""Exact comparison of opaque, integer-aligned paint rectangles on white."""

_LIMIT = (1 << 31) - 1
_WHITE = (255, 255, 255)


def _integer(value, low, high, name):
    # Compare bounds before conversion: even an enormous Python int must
    # fail cleanly, without first converting it to a float or string.
    if type(value) not in (int, float) or not low <= value <= high:
        raise ValueError(f"invalid {name}")
    if type(value) is float and not value.is_integer():
        raise ValueError(f"fractional {name}")
    return int(value)


def _clip(rectangles, width, height):
    if type(rectangles) is not list or len(rectangles) > 10000:
        raise ValueError("expected a list of at most 10000 paint rectangles")
    for rect in rectangles:
        if type(rect) is not list or len(rect) != 7:
            raise ValueError("expected [x, y, width, height, r, g, b]")
        x, y = (_integer(v, -_LIMIT, _LIMIT, "paint coordinate") for v in rect[:2])
        w, h = (_integer(v, 0, _LIMIT, "paint size") for v in rect[2:4])
        color = tuple(_integer(v, 0, 255, "RGB byte") for v in rect[4:])
        left, right = max(0, x), min(width, x + w)
        top, bottom = max(0, y), min(height, y + h)
        if left < right and top < bottom:
            yield left, top, right, bottom, color


def _row(rectangles, y, columns):
    row = [_WHITE] * (len(columns) - 1)
    for left, top, right, bottom, color in rectangles:
        if top <= y < bottom:
            start, stop = columns[left], columns[right]
            row[start:stop] = [color] * (stop - start)
    return row


def compare(actual: list[list[float]], expected: list[list[float]],
            width=800, height=600) -> dict:
    """Compare in paint order; report the first differing pixel in row order."""
    width = _integer(width, 1, 16384, "viewport width")
    height = _integer(height, 1, 16384, "viewport height")
    actual = list(_clip(actual, width, height))
    expected = list(_clip(expected, width, height))

    # All pixels between consecutive boundaries have the same final color.
    # Painting these runs exactly avoids allocating two full framebuffers.
    xs, ys = {0, width}, {0, height}
    for layer in (actual, expected):
        for left, top, right, bottom, _ in layer:
            xs.update((left, right))
            ys.update((top, bottom))
    xs, ys = sorted(xs), sorted(ys)
    columns = {x: index for index, x in enumerate(xs)}
    count, first = 0, None
    for top, bottom in zip(ys, ys[1:]):
        a = _row(actual, top, columns)
        b = _row(expected, top, columns)
        if a == b:
            continue
        for i, (got, wanted) in enumerate(zip(a, b, strict=True)):
            if got == wanted:
                continue
            count += (xs[i + 1] - xs[i]) * (bottom - top)
            if first is None:
                first = dict(x=xs[i], y=top, actual=list(got), expected=list(wanted))
    return dict(status="failed" if count else "passed", differing_pixels=count,
                first_difference=first)
