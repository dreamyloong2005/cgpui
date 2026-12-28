"""Paint a fixed block/float control with its own colors, borders and digits."""
from math import isfinite

from .position_style import PALETTE, px
from .row_ink_atlas import word


def _box(commands, frame, fill, stroke, patterns):
    def append(op, rgb):
        commands.append(" ".join(map(str, [op, *frame, *rgb.to_bytes(3, "big")])))

    if fill is not None:
        append("R", fill)
    if not stroke:
        return 0
    length, kind, color = stroke.split()
    if kind != "solid" and not (patterns and kind in ("dotted", "dashed")):
        raise ValueError("unexpected reference border")
    edge = px(length)
    append(f"B {edge}", PALETTE[color])
    return edge


def stream(panel, probes, *, patterns=False):
    commands = []
    _box(commands, panel["outer"], *panel["host"], patterns)
    for (digit, fill, stroke, css), frame in panel["items"]:
        edge = _box(commands, frame, fill, stroke, patterns)
        if not digit:
            continue
        # The atlas describes an isolated glyph. Position it on the
        # control's own line without requesting any Flex/control geometry.
        width, height, atlas = probes.pop(digit).split(maxsplit=2)
        width, height = float(width), float(height)
        if not all(isfinite(v) and 0 < v <= 128 for v in (width, height)):
            raise ValueError("invalid reference glyph metrics")
        x, y, w, _ = frame
        style = dict(css)
        leading = px(style["line-height"]) - height if "line-height" in style else 0
        left = x + ((w-width)/2 if style.get("text-align") == "center" else edge)
        commands.append(word(atlas, digit, left, y+edge+leading/2, PALETTE[style.get("color", "black")]))
    if probes:
        raise ValueError("unused tile digit")
    return " ".join([str(len(commands)), *commands])
