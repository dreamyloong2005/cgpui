"""Preserve full glyph runs while applying the native scissor, even to hidden labels."""
from . import self_ink_stream, table_ink_glyphs


def _stream(parts):
    return " ".join([str(len(parts)), *parts])


def split(stream, commands):
    tokens = iter(stream.split())
    if int(next(tokens, "")) != len(commands):
        raise ValueError("incomplete stack clip stream")
    clips, full, visible = [], [], []
    for command in commands:
        if next(tokens, "") != "C":
            raise ValueError("missing stack scissor")
        clip = [float(int(next(tokens, ""))) for _ in range(4)]
        if min(clip[:2]) < 0 or min(clip[2:]) <= 0 or next(tokens, "") != "G":
            raise ValueError("invalid stack scissor or command")
        glyph = self_ink_stream._glyph(tokens, 0, 0)
        (label, rgb, _), ink = table_ink_glyphs.label(iter(glyph.split()[1:]), clip)
        if label != command[0] or rgb != command[5]:
            raise ValueError("different stack glyph or color")
        clips.append(clip)
        full.append(glyph)
        if ink:
            visible.append(ink)
    if next(tokens, None) is not None or not visible:
        raise ValueError("missing or extra clipped paint")
    return clips, _stream(full), _stream(visible)
