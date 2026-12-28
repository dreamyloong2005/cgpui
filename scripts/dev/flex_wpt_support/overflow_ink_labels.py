"""Compare native clipped, rotated masks with RTL labels on the border control."""
import zlib

from grid_wpt_support.png import _chunks
from . import self_ink_stream, self_ink_text


def _pixels(png):
    # visual_pixels writes a single unfiltered RGB image with 1-byte row markers.
    data = zlib.decompress(b"".join(payload for code, payload in _chunks(png) if code == b"IDAT"))
    return data


def compare(items, cells, goal, draws, rects, raw, probes):
    tokens = iter(raw.split())
    n = len(items)-1
    if next(tokens, "") != "labels" or int(next(tokens, "")) != n:
        raise ValueError("missing overflow text")
    labels = list(self_ink_stream._rectangles(draws, 0, 0))
    control = list(self_ink_stream._rectangles(rects, 0, 0))
    for cell, rect in zip(cells[1:], goal[1:], strict=True):
        if next(tokens, "") != "G":
            raise ValueError("missing overflow glyph")
        labels.append(self_ink_stream._glyph(tokens, 0, 0))
        control.extend(self_ink_text.labels(cell, rect, probes, None))
    if next(tokens, None) is not None:
        raise ValueError("extra overflow text")
    actual, a = self_ink_stream.image(goal[0], labels)
    target, b = self_ink_stream.image(goal[0], control)
    if a["glyph_runs"] != [i["text"] for i in items[1:]] or a["glyph_runs"] != b["glyph_runs"]:
        raise ValueError("different overflow words")
    count = 0
    if actual != target:
        left, right = _pixels(actual), _pixels(target)
        stride = 1+3*a["width"]
        count = sum(left[i:i+3] != right[i:i+3] for row in range(0, len(left), stride)
                    for i in range(row+1, row+stride, 3))
    return dict(viewport=goal[0], match=actual == target, differing_pixels=count,
                actual_sha256=a["sha256"], control_sha256=b["sha256"],
                glyph_runs=a["glyph_runs"], control_glyph_runs=b["glyph_runs"])
