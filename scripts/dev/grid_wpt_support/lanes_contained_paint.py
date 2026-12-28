"""Exact native shape commands, including opacity, uniform radii and glyph masks."""
from hashlib import sha256
import math

from . import glyph_paint, lanes_visual_paint, pixels, protocol


def _shape(part, box, size):
    fields = list(map(float, part.split()))
    if len(fields) != 13 or not all(map(math.isfinite, fields)):
        raise ValueError("invalid containment shape")
    x, y, w, h, *paint = fields
    if min(w, h) <= 0 or (size and [x, y, w, h] != [0, 0, *size]):
        raise ValueError("invalid containment paint bounds")
    def ink(prefix):
        return [box.get(prefix+"_"+key, -1) for key in "rgb"]
    expected = [*ink("fill"), box.get("opacity", 1), box.get("radius", 0),
                box.get("border_top", 0), *ink("stroke")]
    if paint != expected:
        raise ValueError("missing containment fill, opacity, radius or stroke")
    return (x, y, w, h), tuple(paint)


def _trace(request, value):
    head, *parts = value.split(" | ")
    width, height = map(float, head.split())
    size = (width, height)
    if not (0 < width <= 800 and 0 <= height <= 600):
        raise ValueError("invalid contained panel dimensions")
    root = request["context"]
    if not height:
        # An explicit zero (unlike 'none') overrides even fixed rows.
        if (parts or request["children"] or root.get("inner_height") != 0 or
                root.get("inner_width") != width or root.get("border_top") or
                any(k.startswith("padding_") for k in root)):
            raise ValueError("unverified blank containment paint")
        return size, []
    boxes = [root, *request["children"]]
    words = glyph_paint._words(request)
    atoms, i = [], 0
    for part in parts:
        if part.startswith("G "):
            if not i or not boxes[i-1].get("paint_label"):
                raise ValueError("unexpected contained glyph owner")
            fields = part.split()
            word, count = bytes.fromhex(fields[1]), int(fields[2])
            if not words[word] or not 1 <= count <= 256 or len(fields) != 3+count*8:
                raise ValueError("unexpected containment text")
            words[word] -= 1
            for offset in range(3, len(fields), 8):
                atoms.append(lanes_visual_paint._atom(fields[offset:offset+8], True))
        else:
            atoms.append(_shape(part, boxes[i], size if not i else None))
            i += 1
    if i != len(boxes) or any(words.values()):
        raise ValueError("missing contained item or glyph")
    return size, atoms


def _logical(case, size, atoms):
    if len(atoms) != 1 or atoms[0][1][3:] != (1, 0, 0, -1, -1, -1):
        raise ValueError("unexpected orthogonal containment paint")
    # The following normal-flow sibling starts after the *measured*
    # physical height. No dimensions are taken from the match file.
    actual = [[*atoms[0][0], *atoms[0][1][:3]]]
    actual.extend([x, y+size[1], *rest] for x, y, *rest in case["following"])
    expected = case["expected_rectangles"]
    return pixels.compare(actual, expected) | dict(actual=actual, expected_rectangles=expected)


def compare(case, value, references):
    target = case.get("reference_case")
    try:
        size, a = _trace(case, value)
        if not target and not references and case.get("following"):
            return _logical(case, size, a)
        if not target and not references and case.get("expected_rectangles"):
            if len(a) != 3 or any(p[3:] != (1, 0, 0, -1, -1, -1) for _, p in a):
                raise ValueError("unexpected contained float paint")
            actual = [[*bounds, *p[:3]] for bounds, p in a]
            expected = case["expected_rectangles"]
            diff = sum(u != v for u, v in zip(actual, expected, strict=True))
            return dict(status="failed" if diff else "passed", actual=actual,
                        expected_rectangles=expected, differing_boxes=diff)
        if (not target or len(references) != 1 or references[0][0] != "ok" or
                protocol.request(0, target) == protocol.request(0, case)):
            raise ValueError("missing independent contained panel")
        other, b = _trace(target, references[0][1])
    except (ValueError, IndexError, OverflowError) as error:
        return dict(status="failed", error=f"invalid containment trace: {error}")
    info = dict(comparison="native containment bounds, fills, radii, strokes, opacity and glyph masks",
                frame_size=size, reference_size=other, actual_sha256=sha256(value.encode()).hexdigest(),
                reference_sha256=sha256(references[0][1].encode()).hexdigest())
    if size != other or not lanes_visual_paint._same(a, b):
        return info | dict(status="failed", error="different native containment paint")
    return info | dict(status="passed", differing_pixels=0)
