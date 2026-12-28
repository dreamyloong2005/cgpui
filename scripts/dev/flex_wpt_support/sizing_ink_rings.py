"""Sample the native rounded strokes and the reference's CSS circles at 1x."""
from math import ceil, hypot, sqrt


def _square(ring):
    x, y, w, h = ring["bounds"]
    edge = ring["width"]
    if w != h or not 0 < 2*edge < w <= 512 or not all(float(v).is_integer() for v in (x, y, w, h)):
        raise ValueError("invalid ring dimensions")
    return int(x), int(y), int(w), edge, ring["rgb"]


def native(ring):
    x, y, size, edge, rgb = _square(ring)
    r = ring["radius"]
    if not 0 < r <= size/2:
        raise ValueError("invalid native corner")
    # Rounded-rectangle signed distance, accounting for straight edges
    # when a radius is less than half the box.
    half = size/2
    for row in range(size):
        v = abs(row+.5-half) - (half-r)
        start = None
        for col in range(size+1):
            u = abs(col+.5-half) - (half-r)
            distance = hypot(max(u, 0), max(v, 0)) + min(max(u, v), 0) - r
            if -edge <= distance < 0:
                if start is None:
                    start = col
            elif start is not None:
                yield [x+start, y+row, col-start, 1, rgb]
                start = None


def control(ring):
    x, y, size, edge, rgb = _square(ring)
    radius = ring["radius"]
    if radius != size/2:
        raise ValueError("reference is not circular")
    # The two intersections of each scanline with the outer and inner
    # circles define disjoint spans. No native curve geometry is reused.
    for row in range(size):
        dy = row+.5-radius
        def span(r):
            dx = sqrt(max(0, r*r - dy*dy))
            return ceil(radius-dx-.5), ceil(radius+dx-.5)
        left, right = span(radius)
        a, b = span(radius-edge)
        for start, end in [(left, a), (b, right)]:
            if end > start:
                yield [x+start, y+row, end-start, 1, rgb]
