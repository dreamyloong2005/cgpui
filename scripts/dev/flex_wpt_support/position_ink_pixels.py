"""Joint overflow capture at 1x. Group opacity is applied once per box."""
from hashlib import sha256
from math import ceil, floor

from .reference_pixels import raster_region


def _extent(groups):
    tiles = [t for batch, _ in groups for t in batch]
    if not tiles:
        raise ValueError("no visible positioning commands")
    x, y = (floor(min([0] + [q[i] for q in tiles])) for i in (0, 1))
    width, height = (ceil(max([0] + [q[i] + q[i+2] for q in tiles])) for i in (0, 1))
    return [x, y, width-x, height-y]


def _render(groups, viewport):
    dx, dy, width, height = viewport
    base = []
    overlays = []
    for batch, opacity in groups:
        shifted = [[x-dx, y-dy, w, h, rgb] for x, y, w, h, rgb in batch]
        if opacity == 1 and not overlays:
            base.extend(shifted)
        elif shifted:
            # Only the final absolute child in the outer-CB family uses
            # opacity. Its first primitive is its opaque background.
            if overlays or opacity == 1:
                raise ValueError("unsupported positioned group opacity")
            overlays.append((shifted, opacity))
    canvas = raster_region(base, width, height)
    for tiles, opacity in overlays:
        layer = raster_region(tiles, width, height)
        x, y, w, h, _ = tiles[0]
        for row in range(floor(y+.5), floor(y+h+.5)):
            start = 3 * (row * width + floor(x+.5))
            end = 3 * (row * width + floor(x+w+.5))
            for i in range(start, end):
                canvas[i] = floor(.5 + opacity * layer[i] + (1-opacity) * canvas[i])
    return canvas


def compare(panels):
    source, control = sha256(), sha256()
    details = []
    for actual, expected in panels:
        viewport = _extent(actual + expected)
        a, b = _render(actual, viewport), _render(expected, viewport)
        source.update(a)
        control.update(b)
        count = 0 if a == b else sum(a[i:i+3] != b[i:i+3] for i in range(0, len(a), 3))
        details.append(dict(viewport=viewport, match=a == b, differing_pixels=count,
                            actual_sha256=sha256(a).hexdigest(), control_sha256=sha256(b).hexdigest()))
    if not details:
        raise ValueError("no positioned panels")
    return dict(match=all(p["match"] for p in details), actual_sha256=source.hexdigest(),
                control_sha256=control.hexdigest(), panels=details,
                differing_pixels=sum(p["differing_pixels"] for p in details))
