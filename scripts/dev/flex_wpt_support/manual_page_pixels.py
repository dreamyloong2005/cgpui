"""Clip continuous, painted CGPUI content at its native fragment boundaries."""
from base64 import b64encode
from hashlib import sha256
import math
import zlib

from . import protocol, visual_pixels


def _bands(text):
    tokens = iter(text.split())
    top, end, total = [float(next(tokens, "")) for _ in range(3)]
    before, after, count = [int(next(tokens, "")) for _ in range(3)]
    if not 0 <= top <= end <= total <= 1024 or not 1 <= count <= 16 or {before, after} - {0, 1}:
        raise ValueError("bad manual page bounds")
    cuts, start = [], top
    for _ in range(count):
        y, h, forced = [float(next(tokens, "")) for _ in range(3)]
        if forced not in (0, 1) or not math.isclose(y, start, abs_tol=0.0002) or not 0 <= h <= 1024:
            raise ValueError("noncontiguous page cut")
        cuts.append(dict(start=y, height=h, forced=bool(forced)))
        start = y + h
    if next(tokens, None) is not None or not math.isclose(start, end, abs_tol=0.0002):
        raise ValueError("incomplete native page stream")
    return dict(top=top, end=end, total=total, before=bool(before), after=bool(after), cuts=cuts)


def _rows(width, height, stream):
    # The shared 1x compositor emits one unfiltered, true-colour IDAT chunk.
    png, info = visual_pixels.render([0, 0, width, height], stream)
    data = zlib.decompress(png[png.index(b"IDAT")+4:])
    stride, pad = 1 + 3 * info["width"], info["padding"]
    if len(data) != stride * info["height"] or any(data[::stride]):
        raise ValueError("unexpected internal PNG encoding")
    offset = 1 + 3*pad
    return [data[i+offset:i+offset+3*width] for i in range(pad*stride, (pad+math.ceil(height))*stride, stride)]


def decode(case, response):
    geometry, boundaries, stream = response.split("|")
    frames = protocol.rectangles(case["box"], geometry)
    width, height = case["sheet"]
    bands = _bands(boundaries)
    if not math.isclose(frames[0][1], bands["top"], abs_tol=0.0002):
        raise ValueError("first fragment not at flex origin")
    rows = _rows(width, bands["total"], stream)
    edges = [0]
    if case["media"] == "print":
        # Match visual_pixels' half-open coverage. A centre on the cut
        # belongs to the next fragment, even if round() would tie up.
        edges.extend(math.ceil(c["start"] - 0.5) for c in bands["cuts"][1:])
        if bands["after"] and case["trailing"]:
            edges.append(math.ceil(bands["end"] - 0.5))
    elif (case["media"] != "screen" or bands["before"] or bands["after"] or
          len(bands["cuts"]) != 1 or bands["cuts"][0]["forced"]):
        raise ValueError("expected continuous screen content")
    edges.append(len(rows))
    pages = []
    for start, stop in zip(edges, edges[1:]):
        h = height if case["media"] == "print" else max(height, stop)
        if not 0 < stop-start <= h:
            raise ValueError("empty or oversized captured sheet")
        pixels = b"".join(rows[start:stop]) + b"\xff" * (3*width*(h-stop+start))
        png = visual_pixels._png(width, h, pixels)
        pages.append(dict(start=start, end=stop, height=h, sha256=sha256(png).hexdigest(),
                          red_pixels=sum(pixels[i:i+3] == b"\xff\0\0" for i in range(0, len(pixels), 3)),
                          png=b64encode(png).decode("ascii")))
    return dict(geometry=frames, fragments=bands, pages=pages)
