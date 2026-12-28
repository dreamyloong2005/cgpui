"""Paint authored reference strips at their independently flowed border boxes."""
from math import isfinite
from .row_ink_atlas import word


def _paint(tag, rect, rgb):
    return " ".join(map(str, [tag, *rect, *rgb.to_bytes(3, "big")]))


def _glyphs(item, rect, probes):
    x, y, w, _ = rect
    if "ahem" in item:
        em = item["ahem"]
        yield _paint("R", [x, y, len(item["text"])*em, em], item["ink"])
        return
    cursor = 0
    for term in item["text"].split():
        spacing, advance, normal, atlas = next(probes, "").split(maxsplit=3)
        gap, width, height = map(float, (spacing, advance, normal))
        if not all(isfinite(v) and 0 < v <= 512 for v in (gap, width, height)):
            raise ValueError("invalid isolated label metrics")
        line = item.get("line", height)
        if item["vertical"]:
            if item["center"] or cursor:
                raise ValueError("unexpected vertical line")
            yield word(atlas, term, y, -x-(line+height)/2, item["ink"], sideways=True)
        else:
            if cursor and cursor + width > w:
                y, cursor = y + line, 0
            left = x + ((w-width)/2 if item["center"] else cursor)
            yield word(atlas, term, left, y+(line-height)/2, item["ink"])
        cursor += width + gap


def stream(strips, plan, frames, probes):
    host, *boxes = frames
    commands, items = [], {}
    for strip, control in zip(strips, plan["strips"], strict=True):
        if len(strips) > 1 and (strip["fill"] >= 0 or strip["border"]):
            raise ValueError("unexpected painted float wrapper")
        if strip["fill"] >= 0:
            commands.append(_paint("R", host, strip["fill"]))
        if strip["border"]:
            commands.append(_paint("B 1", host, 0))
        for item, row in zip(strip["items"], control["items"], strict=True):
            i = row["index"]
            if i in items or item["z"]:
                raise ValueError("unexpected label reference order")
            items[i] = item
            if item["fill"] >= 0:
                commands.append(_paint("R", boxes[i], item["fill"]))
    if sorted(items) != list(range(len(boxes) - int(bool(plan["back"])))):
        raise ValueError("missing reference label")
    # The isolated probes arrive in source order. Each atlas is keyed by
    # the reference word, and no ink may come from the positioned error box.
    masks = {i: list(_glyphs(items[i], boxes[i], probes)) for i in sorted(items)}
    for i in items:
        commands.extend(masks[i])
    return " ".join([str(len(commands)), *commands])
