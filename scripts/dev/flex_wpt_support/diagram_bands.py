"""Pass authored hard stops, never computed rectangles, to the paint host."""


def brush(fill, index=0):
    axis, repeat, bands = fill["axis"], fill["repeat"], fill["bands"]
    if (axis not in ("bottom", "right") or type(repeat) is not bool or
            not 1 <= len(bands) <= 128):
        raise ValueError("invalid diagram gradient")
    fields = ["bands", index, axis, int(repeat), len(bands)]
    last = 0
    for start, end, color in bands:
        if (any(type(v) is not int for v in (start, end, color)) or
                not last == start < end <= 2048 or not 0 <= color <= 0xffffff):
            raise ValueError("invalid diagram stop")
        fields.extend([start, end, color])
        last = end
    return bands[0][2], fields
