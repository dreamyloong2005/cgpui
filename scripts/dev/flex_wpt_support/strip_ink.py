"""Capture each overflow strip before placing and clipping it on the page."""
from hashlib import sha256
from math import ceil, floor

from . import panel_controls, reference_pixels
from .panel_surface import document, origins


def _local(actual, expected):
    both = actual + expected
    if not actual or not expected:
        raise ValueError("missing strip ink")
    # A common integer origin keeps fractional edges on the CSS pixel grid.
    x = floor(min(r[0] for r in both))
    y = floor(min(r[1] for r in both))
    width = ceil(max(r[0]+r[2] for r in both)) - x
    height = ceil(max(r[1]+r[3] for r in both)) - y

    def draw(tiles):
        shifted = ([left-x, top-y, w, h, rgb] for left, top, w, h, rgb in tiles)
        return reference_pixels.raster_region(shifted, width, height)

    a, b = draw(actual), draw(expected)
    count = 0 if a == b else sum(a[i:i+3] != b[i:i+3] for i in range(0, len(a), 3))
    return dict(viewport=[x, y, width, height], match=a == b, differing_pixels=count,
                actual_sha256=sha256(a).hexdigest(), control_sha256=sha256(b).hexdigest())


def _styles(items):
    # Native non-uniform borders are already four solid draws. Uniform
    # strokes are B primitives in paint order, not keyed by their color.
    for _, edges in items:
        if not edges:
            continue
        styles = {style for _, style, _ in edges.values()}
        if len(styles) != 1:
            raise ValueError("mixed edge patterns")
        style, = styles
        if len(edges) == 4 and len({n for n, _, _ in edges.values()}) == 1:
            yield style
        elif style != "solid":
            raise ValueError("nonuniform patterned edge")


def capture(case, frames, streams, rectangles):
    expected, actual, details = [], [], []
    panels = zip(streams, case["surface"]["shells"], case["identities"], case["strip_controls"],
                 origins(case, frames), origins(case, case["expected"]), strict=True)
    for stream, shell, keys, layers, start, fixed in panels:
        styles = _styles([shell, *keys])
        ink = list(rectangles(stream, (0, 0), styles))
        target = list(panel_controls.strip(layers))
        details.append(_local(ink, target))
        actual.extend(document(ink, start))
        expected.extend(document(target, fixed))
    if not details:
        raise ValueError("missing strips")
    return expected, actual, details
