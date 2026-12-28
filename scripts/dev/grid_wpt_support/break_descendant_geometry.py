"""Project the positioned descendants of a static wrapper onto the Grid's own row lines."""


def measure(width, page, tracks, gap, stack, layers, empty):
    clips, fills, rects = [], [], []
    items, children, rows = [], [], []

    def split(parent, leaf, source, destination, height, color):
        while height:
            column, offset = divmod(destination, page)
            h = min(height, page - offset)
            if color is not None:
                rects.append([len(clips), column, 0, offset, width, h, color])
            clips.append([parent, leaf, 0, source, width, h, column, offset])
            height -= h
            source += h
            destination += h

    first, middle, last = tracks
    if not first or first > page or not last:
        raise ValueError("expected definite outer rows")
    rows.append([0, first])
    items.append([0, 0, width, first])
    split(0, -1, 0, 0, first, 1)
    top = first + gap
    if stack:
        if middle is not None or len(stack) != 2 or max(stack) > page or not top + stack[0] <= page < top + sum(stack):
            raise ValueError("expected a split between the two avoid blocks")
        middle = sum(stack)
        items.append([0, top, width, middle])
        split(1, -1, top, top, stack[0], None)
        extra = page - top - stack[0]
        if extra:
            fills.append([len(clips) - 1, 0, top + stack[0], extra, -1])
        split(1, -1, top + stack[0], page, stack[1], None)
    else:
        if not middle:
            raise ValueError("expected a definite empty middle track")
        extra = 0
    rows.extend([[top, middle], [top + middle + gap, last]])
    size = rows[-1][0] + last
    extent = size + extra

    # Grid 2 §10.1: a trailing auto uses the padding edge, while an
    # explicit end line excludes the following gutter. Empty tracks do
    # not defer the positioned box to a fresh column.
    for i, (line, end, color) in enumerate(layers):
        y = rows[line][0]
        bottom = size if end is None else sum(rows[end - 1])
        dest = y + (extra if line == 2 else 0)
        children.append([0, 1, 0, y, width, bottom - y])
        split(0, i, y, dest, bottom - y, color)
        # Stretch into the new area without mutating the old source.
        new_end = bottom + extra
        at = dest + bottom - y
        owner = len(clips) - 1
        while at < new_end:
            column, offset = divmod(at, page)
            length = min(page - offset, new_end - at)
            fills.append([owner, column, offset, length, color])
            at += length
    if empty:
        children.append([0, 0, 0, 0, width, 0])
    if stack:
        children.extend([[1, 0, 0, top, width, stack[0]], [1, 0, 0, top + stack[0], width, stack[1]]])
    return dict(page=page, size=[width, size], rows=rows, extent=extent, overflow=extent,
                columns=(extent + page - 1) // page, items=items, children=children,
                clips=clips, fills=fills, rects=rects)
