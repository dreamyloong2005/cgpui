"""Independent CSS Images farthest-corner ellipse, sampled on the match page's crop."""
from hashlib import sha256
from math import floor, hypot, sqrt

from . import square_commands


def _reference(view, child, gradient):
    x, y, w, h = child
    if min(w, h) <= 0:
        raise ValueError("empty radial reference")
    percent, *stops = gradient
    if len(stops) != 3 or not 0 < percent < 100:
        raise ValueError("invalid radial reference")
    colors = [v.to_bytes(3, "big") for v in stops]
    cx, cy = x+w, y+h*percent/100
    # Start at farthest-side, then enlarge both radii until the farthest
    # corner touches the ellipse. CSS default stops are at 0%, 50%, 100%.
    rx, ry = sqrt(2)*w, sqrt(2)*max(cy-y, y+h-cy)
    output = bytearray()
    for j in range(int(view[3])):
        for i in range(int(view[2])):
            t = min(1., hypot((i+.5-cx)/rx, (j+.5-cy)/ry))
            step = int(t >= .5)
            part = t*2-step
            output.extend(floor(.5+(1-part)*a+part*b)
                          for a, b in zip(colors[step], colors[step+1], strict=True))
    return bytes(output)


def compare(items, cells, frames, goal, drawing, raw):
    trace = []
    square_commands.decode(items, drawing, trace=trace)
    draw, = trace
    tag, data = raw.split()
    view, child = goal
    if (tag != "radial" or draw["bounds"] != frames[1] or draw["clip"] != frames[0] or
            view[:2] != [0, 0] or not all(0 < n <= 512 and int(n) == n for n in view[2:])):
        raise ValueError("different gradient fill or crop")
    actual = bytes.fromhex(data)
    target = _reference(view, child, cells[-1]["radial"])
    if len(actual) != len(target):
        raise ValueError("missing radial samples")
    count = sum(actual[i:i+3] != target[i:i+3] for i in range(0, len(target), 3))
    return dict(viewport=view, match=actual == target, differing_pixels=count, radial_pixels=len(actual)//3,
                actual_sha256=sha256(actual).hexdigest(), control_sha256=sha256(target).hexdigest(),
                draw=draw, radial=items[-1]["radial"], control_radial=cells[-1]["radial"])
