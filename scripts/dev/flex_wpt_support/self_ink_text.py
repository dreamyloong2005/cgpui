"""Independent line breaks and coordinates for the control's isolated glyphs."""
from math import isfinite

from .position_style import edges, px
from .row_ink_atlas import word


def _lines(text, width, probes):
    for forced in text.split("\0"):
        line, used = [], 0
        for label in forced.split():
            space, w, h, atlas = next(probes, "").split(maxsplit=3)
            space, w, h = map(float, (space, w, h))
            if not all(isfinite(v) and 0 < v <= 1024 for v in (space, w, h)):
                raise ValueError("invalid isolated self-alignment word")
            if used and used + space + w > width + .0001:
                yield line, used
                line, used = [], 0
            if used:
                used += space
            line.append((label, used, h, atlas))
            used += w
        if not line:
            raise ValueError("empty label line")
        yield line, used


def labels(cell, frame, probes, baseline):
    css = cell["style"]
    x, y, w, h = frame
    t, r, b, l = cell["widths"]
    pad = edges(css, "padding")
    x, y = x+l+pad["padding_left"], y+t+pad["padding_top"]
    w -= l+r+pad["padding_left"]+pad["padding_right"]
    h -= t+b+pad["padding_top"]+pad["padding_bottom"]
    vertical = css.get("writing-mode")
    width = h if vertical else w
    right = css.get("text-align", "right" if css.get("direction") == "rtl" else "left") == "right"
    for i, (line, used) in enumerate(_lines(cell["text"], width, probes)):
        inset = width-used if right else 0
        for text, offset, natural, atlas in line:
            lh = px(css["line-height"]) if "line-height" in css else natural
            center = (i + .5)*lh
            if vertical:
                cross = x + (w-center if vertical.endswith("-rl") else center)
                yield word(atlas, text, y+inset+offset, -cross-natural/2, sideways=True)
            else:
                top = center - natural/2
                if "raise" in cell:
                    if not baseline or i or len(line) != 1:
                        raise ValueError("invalid shifted label")
                    # The first glyph pen of this isolated single-word probe
                    # supplies the unshifted alphabetic baseline.
                    top = baseline - cell["raise"] - float(atlas.split()[3])
                yield word(atlas, text, x+inset+offset, y+top)
