"""Independent one-track Grid and positioned-box projection for CSS Break."""
from typing import NamedTuple


class Block(NamedTuple):
    width: int
    height: int
    color: int | None
    avoid: bool


class Item(NamedTuple):
    width: int
    height: int
    color: int | None
    children: list[Block]
    absolute: bool
    start: int | None
    end: int | None
    align: str
    below: int | None
    force: bool


def aligned(item, start, end):
    if item.below is not None:
        return end + item.below - item.height
    space = end - start - item.height
    if item.align == "center" and not space % 2:
        return start + space // 2
    if item.align not in ("start", "end"):
        raise ValueError("unsupported static alignment")
    return start + (space if item.align == "end" else 0)


def slices(result, i, item, y, dest, *, whole=False):
    if dest < 0:
        raise ValueError("unexpected negative start")
    parts = []
    if item.color is not None:
        parts.append((0, item))
    top = 0
    for block in item.children:
        result["children"].append([i, 0, y + top, block.width, block.height])
        if block.color is not None:
            parts.append((top, block))
        top += block.height
    chunks = [b.height for b in item.children if b.avoid]
    if chunks and (sum(chunks) != item.height or max(chunks) > 100 or whole):
        raise ValueError("unexpected avoid stack")
    source = 0
    while source < item.height:
        col, at = divmod(dest, 100)
        h = item.height - source
        if chunks:
            h = chunks.pop(0)
            if at + h > 100:
                if not source:
                    raise ValueError("expected a fitting initial block")
                result["fills"].append([len(result["clips"]) - 1, col, at, 100 - at])
                dest += 100 - at
                col, at = col + 1, 0
        elif not whole:
            h = min(h, 100 - at)
        result["clips"].append([i, 0, y + source, item.width, h, col, at])
        for top, block in parts:
            start = max(source, top)
            end = min(source + h, top + block.height)
            if end > start:
                result["rects"].append([i, col, 0, at + start - source, block.width, end - start, block.color])
        source += h
        dest += h
    return dest


def measure(width, height, rows, items, *, outside, wrapper):
    normal, positioned = {}, []
    result = dict(forced=[], clips=[], rects=[], fills=[], children=[], items=[None] * len(items))
    for i, item in enumerate(items):
        if item.absolute:
            positioned.append((i, item))
            continue
        line = len(normal) if item.start is None else item.start
        if line in normal:
            raise ValueError("unexpected row peers")
        normal[line] = (i, item)
        while line >= len(rows):
            rows.append(None)
        if rows[line] is None:
            rows[line] = item.height
    if None in rows:
        raise ValueError("empty auto row")
    source, target = [0], [0]
    for line, length in enumerate(rows):
        start = target[-1]
        end = start + length
        if line in normal:
            i, item = normal[line]
            if item.force:
                result["forced"].append(line)
                start += -start % 100
                target[-1] = start
            y = aligned(item, source[-1], source[-1] + length)
            result["items"][i] = [0, 0, y, item.width, item.height]
            reached = slices(result, i, item, y, start + y - source[-1])
            end = max(start + length, reached)
        source.append(source[-1] + length)
        target.append(end)
    size = height if height is not None else source[-1]
    extent = height if height is not None else target[-1]
    overflow = max(extent, target[-1])
    cb = [0, 0, 100, 100] if outside else [0, 0, width, size] if wrapper else []
    for i, item in positioned:
        # An external containing block sizes the item but does not change
        # its static alignment in the Grid content box (Grid 2 §10.2).
        def position(lines, bottom):
            if cb:
                return aligned(item, 0, bottom)
            a = lines[item.start] if item.start is not None else 0
            b = lines[item.end] if item.end is not None else bottom
            return aligned(item, a, b)
        y = position(source, size)
        result["items"][i] = [1, 0, y, item.width, item.height, *cb]
        reached = slices(result, i, item, y, position(target, extent), whole=outside)
        if not outside:
            overflow = max(overflow, reached)
    # Tree geometry stays in source order; absolute ink follows normal paint.
    result["children"].sort(key=lambda child: child[0])
    return dict(result, rows=rows, size=[width, size], extent=extent, overflow=overflow,
                columns=(overflow + 99) // 100)
