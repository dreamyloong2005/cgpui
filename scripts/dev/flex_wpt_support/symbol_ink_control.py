"""Exact nonzero-winding coverage for the control's rectangular SVG contours."""
from math import floor
import re


def _contour(path):
    match = re.fullmatch(r"M(\d+) (\d+)((?:[VH]\d+)+)", path)
    if not match:
        raise ValueError("unsupported SVG path")
    points = [(int(match[1]), int(match[2]))]
    for axis, value in re.findall(r"([VH])(\d+)", match[3]):
        x, y = points[-1]
        points.append((int(value), y) if axis == "H" else (x, int(value)))
    if points[0] != points[-1]:
        points.append(points[0])
    if len(points) != 5 or any(a == b or a[0] != b[0] and a[1] != b[1] for a, b in zip(points, points[1:])):
        raise ValueError("not a rectangular path")
    xs, ys = map(set, zip(*points))
    if len(xs) != 2 or len(ys) != 2 or len(set(points)) != 4:
        raise ValueError("invalid SVG contour")
    area = sum(x*v-y*u for (x, y), (u, v) in zip(points, points[1:]))
    return (min(xs), min(ys), max(xs), max(ys)), (1 if area > 0 else -1)


def _contours(resource):
    if resource["kind"] == "rect":
        return [((0, 0, *resource["size"]), 1)]
    path = resource["path"]
    if not path.endswith("z"):
        raise ValueError("unclosed icon")
    contours = [_contour(p) for p in path[:-1].split("z")]
    if len(contours) == 1:
        return contours
    (outer, a), (inner, b) = contours
    if any(not outer[i] < inner[i] < inner[i+2] < outer[i+2] for i in (0, 1)):
        raise ValueError("non-nested icon contours")
    return contours if a != b else contours[:1]


def pixels(resource, width, height):
    # No root viewBox for a direct path. A <use> instead fits its
    # symbol's viewBox via the default xMidYMid meet transform.
    dx = dy = 0
    scale = 1
    if "viewbox" in resource:
        x, y, w, h = resource["viewbox"]
        if min(w, h) <= 0:
            raise ValueError("empty SVG viewBox")
        scale = min(width/w, height/h)
        dx, dy = (width-w*scale)/2-x*scale, (height-h*scale)/2-y*scale
    rects = [(dx+x*scale, dy+y*scale, dx+r*scale, dy+b*scale, sign)
             for (x, y, r, b), sign in _contours(resource)]
    color = resource["fill"].to_bytes(3, "big") + b"\xff"
    rgba = bytearray()
    for y in range(height):
        for x in range(width):
            area = sum(sign * max(0, min(x+1, r)-max(x, l)) * max(0, min(y+1, b)-max(y, t))
                       for l, t, r, b, sign in rects)
            rgba.extend(floor(abs(area)*v+.5) for v in color)
    return bytes(rgba)
