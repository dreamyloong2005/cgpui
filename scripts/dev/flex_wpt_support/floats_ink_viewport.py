"""Render hidden failure flags before clipping them against blank.html."""
from hashlib import sha256
from math import ceil
import zlib

from . import self_ink_stream, visual_pixels
from .reference_pixels import WIDTH, HEIGHT


def _crop(png, info, rise):
    # visual_pixels produces one unfiltered RGB block and an overflow guard.
    data = zlib.decompress(png[png.index(b"IDAT")+4:])
    stride, pad = 1 + 3*info["width"], info["padding"]
    if len(data) != info["height"]*stride or any(data[::stride]):
        raise ValueError("invalid internal viewport encoding")
    start = (pad+rise)*stride + 1 + 3*pad
    return b"".join(data[i:i+3*WIDTH] for i in range(start, start+HEIGHT*stride, stride))


def capture(stream, items, frames):
    # Include the UA body margin. Keep actual out-of-view paint, including
    # atlas coverage, on a larger surface so missing draws cannot pass.
    if frames[0][2] != WIDTH-16:
        raise ValueError("unknown body margins")
    rise = max(0, ceil(-min(r[1] for r in frames)))
    commands = self_ink_stream.actual(stream, items, 8, rise+8)
    png, info = self_ink_stream.image([0, 0, WIDTH, HEIGHT+rise], commands)
    if not info["rectangles"] or info["glyph_runs"] != [w for i in items for w in i.get("text", "").split()]:
        raise ValueError("missing offscreen failure flag")
    pixels = _crop(png, info, rise)
    blank = b"\xff" * (3*WIDTH*HEIGHT)
    actual, target = (visual_pixels._png(WIDTH, HEIGHT, rgb) for rgb in (pixels, blank))
    count = 0 if pixels == blank else sum(pixels[i:i+3] != b"\xff"*3 for i in range(0, len(pixels), 3))
    return dict(actual_sha256=sha256(actual).hexdigest(), control_sha256=sha256(target).hexdigest(),
                match=actual == target, viewport=[0, 0, WIDTH, HEIGHT], visible_pixels=count,
                unclipped_sha256=info["sha256"], origin=[8, rise+8], rectangles=info["rectangles"],
                glyph_runs=info["glyph_runs"], control_rectangles=[], control_glyph_runs=[])
