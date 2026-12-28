"""Strict native viewport comparisons for ordinary Grid overflow diagrams."""
import math

from . import float_diagrams, glyph_paint, protocol
from .layout_scroll_frames import CLASSIC

DX, DY = CLASSIC["gutter_width"], CLASSIC["gutter_height"]
MODES = {"auto": 0, "scroll": 1, "hidden": 2}


def options(root):
    x, y = (root.pop("overflow-"+axis, None) for axis in "xy")
    if x not in MODES or y not in MODES:
        raise ValueError("expected two computed overflow values")
    return dict(bar_width=DX, bar_height=DY, overflow_x=MODES[x], overflow_y=MODES[y])


def _read(data, labels=False):
    raw, sep, stream = data.partition(" : ")
    values = list(map(float, raw.split()))
    if not sep or len(values) != 13 or not stream or not all(map(math.isfinite, values)):
        raise ValueError("missing scrollbar snapshot or paint")
    w, h, x, y, cw, ch, sw, sh, horizontal, vertical, baseline, left, top = values
    if (min(w, h, cw, ch) <= 0 or cw > sw or ch > sh or horizontal not in (0, 1) or vertical not in (0, 1)
            or x not in (0, DX*vertical) or y or w-cw != DX*vertical or h-ch != DY*horizontal
            or abs(left) > sw-cw or abs(top) > sh-ch):
        raise ValueError("invalid physical scrollbar dimensions")
    if labels:
        return values, stream
    paint = list(map(float, stream.split()))
    if len(paint) % 7 or not all(map(math.isfinite, paint)):
        raise ValueError("incomplete scrollport paint command")
    rects = [paint[i:i+7] for i in range(0, len(paint), 7)]
    if any(l < x or t < y or min(a, b) <= 0 or l+a > x+cw or t+b > y+ch or
           any(not (0 <= c <= 255 and c.is_integer()) for c in rgb)
           for l, t, a, b, *rgb in rects):
        raise ValueError("paint outside scrollport")
    return values, rects


def compare(row, value, references):
    labels = "reference_case" in row
    try:
        frame, actual = _read(value, labels)
        if labels:
            ref = row["reference_case"]
            if (len(references) != 1 or references[0][0] != "ok" or
                    protocol.request(0, ref) == protocol.request(0, row)):
                raise ValueError("expected independent block scroll frame")
            target, paint = _read(references[0][1], True)
        else:
            target, paint = row["expected_frame"], row["expected_rectangles"]
        if frame != target:
            return dict(status="failed", error="different scroll frame", frame=frame, expected_frame=target)
        if labels:
            result = glyph_paint.compare(row, actual, [("ok", paint)])
        else:
            if not paint or not float_diagrams.contained(actual+paint):
                raise ValueError("missing or clipped scrollport diagram")
            result = float_diagrams.compare(actual, paint)
        return result | dict(frame=frame, expected_frame=target)
    except ValueError as error:
        return dict(status="failed", error=str(error))
