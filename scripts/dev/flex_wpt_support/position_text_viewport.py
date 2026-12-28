"""Clip negative fills and real atlas masks after recording the full paint stream."""
from hashlib import sha256

from . import self_ink_stream, table_ink_glyphs, visual_pixels


def _clip(commands, bounds):
    for command in commands:
        tokens = iter(command.split())
        tag = next(tokens, "")
        if tag == "G":
            _, clipped = table_ink_glyphs.label(tokens, bounds)
            if clipped:
                yield clipped
        elif tag == "R":
            x, y, w, h, rgb = visual_pixels._rect(tokens)
            left, top = max(0, x), max(0, y)
            right, bottom = min(bounds[2], x+w), min(bounds[3], y+h)
            if right > left and bottom > top:
                yield " ".join(map(str, ["R", left, top, right-left, bottom-top, *rgb]))
        else:
            raise ValueError("unsupported positioned text decoration")
        if next(tokens, None) is not None:
            raise ValueError("extra positioned paint")


def pair(stream, items, target, frames, vertical):
    observed = list(self_ink_stream.actual(stream, items, 0, 0))
    all_words = [bytes.fromhex(c.split()[1]).decode("ascii") for c in observed if c.startswith("G ")]
    if all_words != [w for i in items for w in i.get("text", "").split()]:
        raise ValueError("missing positioned labels")
    view = frames[0] if vertical else [0., 0., 800., 600.]
    actual, a = self_ink_stream.image(view, observed if vertical else _clip(observed, view))
    goal, b = self_ink_stream.image(view, target)
    return dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == goal,
                viewport=view, rectangles=a["rectangles"], control_rectangles=b["rectangles"],
                glyph_runs=a["glyph_runs"], control_glyph_runs=b["glyph_runs"], source_runs=all_words,
                stream_sha256=sha256(stream.encode("ascii")).hexdigest(), control_frames=frames)
