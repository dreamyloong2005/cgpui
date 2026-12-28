"""Draw independent margin controls; no subject box or gap is consulted."""
from math import isfinite

from .position_style import PALETTE, px
from .row_ink_atlas import word


def _lines(text, available, probes):
    lines = [[]]
    used = 0
    for label in text.split():
        space, w, h, atlas = next(probes, "").split(maxsplit=3)
        space, w, h = float(space), float(w), float(h)
        if not all(isfinite(n) and 0 < n < 1024 for n in (space, w, h)):
            raise ValueError("invalid gap word metrics")
        if used and used + space + w > available + .0001:
            used = 0
            lines.append([])
        if used:
            used += space
        lines[-1].append((label, used, w, h, atlas))
        used += w
    return lines


def _text(node, frame, style, probes):
    x, y, width, height = frame
    mode = style.get("writing-mode")
    size = height if mode else width
    rgb = PALETTE[node["style"].get("color", "black")]
    lines = _lines(node["text"], size, probes)
    for i, line in enumerate(lines):
        left = size - sum(line[-1][1:3]) if style.get("direction") == "rtl" else 0
        for label, offset, _, h, atlas in line:
            lh = px(style["line-height"]) if "line-height" in style else h
            middle = (i+.5)*lh
            if mode:
                center = x + (width - middle if mode == "vertical-rl" else middle)
                yield word(atlas, label, y + left + offset, -center-h/2, rgb, sideways=True)
            else:
                yield word(atlas, label, x + left + offset, y + middle-h/2, rgb)


def stream(host, frames, probes):
    commands = []
    for node, rect in zip([host, *host["children"]], frames, strict=True):
        color = PALETTE[node["style"]["background-color"]]
        commands.append(" ".join(map(str, ["R", *rect, *color.to_bytes(3, "big")])))
        if node.get("text"):
            commands.extend(_text(node, rect, host["style"], probes))
    if next(probes, None) is not None:
        raise ValueError("extra gap glyphs")
    return " ".join([str(len(commands)), *commands])
