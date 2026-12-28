"""Independent geometry for equal-width tracks in the pinned CSS Break panels."""
from collections import defaultdict
import re


def pixels(value):
    if not re.fullmatch(r"[0-9]+px", value):
        raise ValueError(f"expected integer px: {value}")
    return int(value[:-2])


def rows(grid, items, width):
    # These sources only need equal columns, single-row named areas,
    # the first definite row and full-row spans. Do not treat a peer's
    # index in the DOM as a row boundary.
    if "grid-template" in grid:
        heights, columns = grid["grid-template"].split(" / ")
    else:
        heights = grid.get("grid-template-rows", "")
        columns = grid.get("grid-template-columns", "auto")
    tracks = columns.split()
    unit = width // len(tracks)
    if unit * len(tracks) != width or any(t not in ("auto", f"{unit}px") for t in tracks):
        raise ValueError("expected equal-width columns")
    areas = [line.split() for line in re.findall("'([^']+)'", grid.get("grid-template-areas", ""))]
    result = defaultdict(list)
    cursor = 0
    for item in sorted(items, key=lambda box: "grid-row-start" not in box[0]):
        style, _ = item
        if "grid-area" in style:
            name = style["grid-area"]
            [(row, names)] = [(i, names) for i, names in enumerate(areas) if name in names]
            start, span = names.index(name), names.count(name)
        else:
            row, start = divmod(cursor, len(tracks))
            span = 2 if style.get("grid-column") == "1 / span 2" else 1
            if start + span > len(tracks) or style.get("grid-row-start", "1") != "1":
                raise ValueError("unsupported item placement")
            cursor += span
        result[row].append((item, start * unit, span * unit))
    return result, [pixels(v) for v in heights.split()]


def forced(item, edge):
    style, children = item
    # Nested Grids here have exactly one row. Ordinary blocks propagate
    # only their leading/trailing child, even through wrappers.
    if style.get("display") != "grid":
        children = children[:1] if edge == "before" else children[-1:]
    return style.get("break-" + edge) == "column" or any(forced(child, edge) for child in children)


def intrinsic(item):
    style, children = item
    return max(pixels(style.get("height", "0px")), pixels(style.get("min-height", "0px")),
               sum(pixels(child.get("height", "0px")) for child, _ in children))


def project(x, width, top, height):
    while height > 0:
        col, y = divmod(top, 100)
        extent = min(100 - y, height)
        yield [col, x, y, width, extent]
        top += extent
        height -= extent


def fragments(peers, top, height):
    # An internal block break in an auto row (040/042) creates an extra
    # background fill between a child's cut and the next column. An empty
    # stretched peer continues from the end of the original row instead.
    cuts = [pixels(children[0][0]["height"]) for (_, children), _, _ in peers
            if len(children) == 2 and children[1][0].get("break-before") == "column"
            and "height" in children[0][0]]
    extra = (-(top + cuts[0])) % 100 if cuts else 0
    pieces = []
    for (style, children), x, width in peers:
        if extra:
            split = cuts[0] if children else height
            pieces.extend(project(x, width, top, split))
            pieces.extend(project(x, width, top + split, height + extra - split))
            continue
        margin = style.get("margin-top", "0px")
        offset = 0 if margin == "auto" else pixels(margin)
        extent = pixels(style["height"]) if "height" in style else height - offset
        if style.get("align-self") == "end" or margin == "auto":
            offset = height - extent
        if style.get("align-self") == "center" or style.get("margin") == "auto 0":
            offset = (height - extent) // 2
        pieces.extend(project(x, width, top + offset, extent))
    return pieces, height + extra


def geometry(grid, items, width):
    groups, fixed = rows(grid, items, width)
    lines = sorted({i + (edge == "after") for i, peers in groups.items() for item, _, _ in peers
                    for edge in ("before", "after") if forced(item, edge)})
    result = []
    top = 0
    for i in range(len(fixed) or len(groups)):
        peers = groups[i]
        height = fixed[i] if fixed else max(intrinsic(item) for item, _, _ in peers)
        avoid = any(style.get("break-inside") == "avoid" for (style, _), _, _ in peers)
        if i in lines or (avoid and top % 100 + height > 100):
            top += -top % 100
        pieces, used = fragments(peers, top, height)
        result.extend(pieces)
        top += used
    return lines, result
