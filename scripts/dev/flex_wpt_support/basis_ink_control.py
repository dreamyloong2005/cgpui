"""Independently paint the no-main-size and floated controls, including visible overflow."""
from .panel_surface import sides


def _glyphs(item, box):
    x, y, width, _ = box
    em, edge = item["em"], item["edge"]
    line = used = 0
    for word in item["text"].split():
        advance = em * len(word)
        if used and used + em + advance > width - 2*edge:
            used = 0
            line += em
        if used:
            used += em
        yield dict(kind="ahem", bounds=[x+edge+used, y+edge+line, advance, em], rgb=item["ink"])
        used += advance


def compose(panel, frames):
    tiles, images, letters = [], [], []
    for item, box in zip(panel["items"], frames, strict=True):
        if item["fill"] is not None:
            tiles.append(box + [item["fill"]])
        edge = item["edge"]
        if edge:
            tiles.extend(sides(box, [edge]*4, item["stroke"]))
        if "text" in item:
            letters.extend(_glyphs(item, box))
        if "resource" in item:
            # Empty canvas pixels are transparent; its own CSS background
            # and border are painted above. Retain its full destination.
            x, y, w, h = box
            images.append(dict(item["resource"], bounds=[x+edge, y+edge, w-2*edge, h-2*edge]))
    tiles.extend(g["bounds"] + [g["rgb"]] for g in letters)
    return tiles, images, letters
