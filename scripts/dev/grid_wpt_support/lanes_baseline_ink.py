"""Exact native paint equivalence when ink edges cannot use a uniform sample grid."""
from collections import Counter
import math

from . import glyph_paint, lanes_diagram, pixels, protocol, sampling


def _rect(fields):
    r = tuple(map(float, fields))
    if (len(r) != 7 or not all(math.isfinite(n) and abs(n) < 2**31 for n in r)
            or min(r[2:4]) <= 0 or any(not (0 <= c <= 255 and c.is_integer()) for c in r[4:])):
        raise ValueError("invalid baseline solid or glyph frame")
    return r


def _parts(row, source):
    tokens = source.split()
    words = glyph_paint._words(row)
    i = 0
    commands = []
    nonblank = False
    while i < len(tokens):
        if tokens[i] == "G":
            if i+3 > len(tokens):
                raise ValueError("truncated baseline trace")
            word = bytes.fromhex(tokens[i+1])
            count = int(tokens[i+2])
            if not 1 <= count <= 256 or not words[word] or i+3+8*count > len(tokens):
                raise ValueError("unexpected baseline glyph run")
            words[word] -= 1
            i += 3
            visible = False
            for _ in range(count):
                x, y, w, h, *rgb = _rect(tokens[i:i+7])
                mask = bytes.fromhex(tokens[i+7])
                i += 8
                if (not all(v.is_integer() for v in (x, y, w, h)) or max(w, h) > 256 or len(mask) != w*h):
                    raise ValueError("invalid native baseline mask")
                visible |= any(mask)
                if not nonblank and min(rgb) != 255:
                    nonblank = any(a and 0 <= x+k%int(w) < glyph_paint.WIDTH
                                   and 0 <= y+k//int(w) < glyph_paint.HEIGHT
                                   for k, a in enumerate(mask))
                commands.append((x, y, w, h, *rgb, mask, word))
            if not visible:
                raise ValueError("empty native glyph mask")
        else:
            commands.append(_rect(tokens[i:i+7]))
            i += 7
        if len(commands) > 1024:
            raise ValueError("excessive baseline trace")
    if not nonblank or not words or any(words.values()):
        raise ValueError("missing baseline glyphs")
    return commands


def _overlap(a, b):
    return all(a[d] < b[d]+b[d+2] and b[d] < a[d]+a[d+2] for d in (0, 1))


def exact(row, actual, target):
    # Multicolumn reference children have a different DOM order. Allow
    # swaps of strictly disjoint commands only, keeping every mask byte,
    # rectangle edge and overlapping command in paint order. This proof
    # applies at *any* sampling resolution; no epsilon or rounding.
    if protocol.request(0, row) == protocol.request(0, row["reference_case"]):
        raise ValueError("identical baseline queries")
    left, right = _parts(row, actual), _parts(row["reference_case"], target)
    if Counter(left) != Counter(right):
        return dict(status="failed", error="different fractional baseline commands")
    for command in left:
        i = right.index(command)
        if any(_overlap(command, earlier) for earlier in right[:i]):
            return dict(status="failed", error="different overlapping baseline paint order")
        right.pop(i)
    return dict(status="passed", comparison="exact native masks and noncommuting paint order",
                commands=len(left), differing_pixels=0)


def compare(row, actual, target, paint):
    if glyph_paint.has_labels(row) or glyph_paint.has_labels(row["reference_case"]):
        result = glyph_paint.compare(row, actual, [("ok", target)])
        if result.get("status") == "unsupported" and result.get("reason", "").startswith("fractional "):
            return exact(row, actual, target)
        return result
    # Opaque Ahem runs, including U+00C9 with ink above its baseline.
    actual, target = paint(actual), paint(target)
    if row.get("intrinsic_baseline"):
        from . import lanes_baseline_intrinsic
        lanes_baseline_intrinsic.validate(row, actual)
        lanes_baseline_intrinsic.validate(row["reference_case"], target)
    # Compare exact half-pixel boundaries on the same lattice on both
    # sides. A tie at a sample center must not mask a real paint delta.
    sampling.validate(actual)
    sampling.validate(target)
    edges = [n for group in (actual, target) for rect in group for n in rect[:4]]
    if any(not float(n).is_integer() for n in edges) and all(float(n * 2).is_integer() for n in edges):
        from . import float_diagrams
        if protocol.request(0, row) == protocol.request(0, row["reference_case"]):
            raise ValueError("identical baseline queries")
        return float_diagrams.compare(actual, target)
    try:
        expected = sampling.sample(target)
    except ValueError as error:
        # At a pixel-center edge require equality of every unquantized
        # command, rather than assuming a rasterizer tie convention.
        if (str(error) != "fractional paint edge near a pixel center" or actual != target
                or not lanes_diagram.visible(target)
                or protocol.request(0, row) == protocol.request(0, row["reference_case"])):
            raise
        return dict(status="passed", comparison="identical fractional native baseline paint",
                    actual=actual, expected_rectangles=target, differing_pixels=0)
    if not pixels.compare([], expected)["differing_pixels"]:
        raise ValueError("blank native baseline reference")
    return dict(pixels.compare(sampling.sample(actual), expected), actual=actual, expected_rectangles=target)
