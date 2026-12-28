"""Reference-side block and inline painting, including fractional object clips."""
from math import ceil, floor

from . import classic_ink_source, self_ink_text, table_ink_glyphs


def attach(host, other):
    source = list(classic_ink_source.describe(host))
    cells = []
    for node in [other, *other["children"]]:
        brush = classic_ink_source.brush(node)
        cells.append(dict(brush, style=node["style"], text=node.get("text", ""),
                          widths=[int(brush["edge"] >= 0)] * 4))
    return dict(surface=dict(classic=[source]), classic_controls=[cells])


def _placement(plan):
    # The geometry checker stores frames in source order. Map each
    # reference item back to its own frame; ignore invisible placeholders.
    if plan == "inline":
        return [0]
    indices, slot = [0] * (1 + len(plan["items"])), 1
    for rank in plan["order"]:
        if isinstance(rank, int):
            indices[rank+1] = slot
            if rank in plan["nested"]:
                slot += 1
        slot += 1
    if not all(indices[1:]):
        raise ValueError("missing classic control frame")
    return indices


def _mask(stream, rect):
    x, y, w, h = rect
    l, t = floor(x), floor(y)
    clip = list(map(float, (l, t, ceil(x+w)-l, ceil(y+h)-t)))
    tokens = iter(stream.split())
    if next(tokens, "") != "G":
        raise ValueError("missing object glyph")
    _, data = table_ink_glyphs.label(tokens, clip)
    if not data or next(tokens, None) is not None:
        raise ValueError("empty or invalid object glyph")
    return data


def paint(case, frames, probes):
    controls, = case["classic_controls"]
    cells = list(zip(controls, _placement(case["expected"]), strict=True))
    for cell, index in cells:
        rect = frames[index]
        if cell["fill"] >= 0:
            yield "R " + " ".join(map(str, [*rect, *cell["fill"].to_bytes(3, "big")]))
        if cell["edge"] >= 0:
            yield "B 1 " + " ".join(map(str, [*rect, *cell["edge"].to_bytes(3, "big")]))
    # Retrieve the isolated masks by the matching source word's slot.
    for cell, index in sorted(cells, key=lambda pair: pair[1]):
        if not cell["text"]:
            continue
        for label in self_ink_text.labels(cell, frames[index], probes, None):
            yield _mask(label, frames[index]) if "overflow" in cell["style"] else label
