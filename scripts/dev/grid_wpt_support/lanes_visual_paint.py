"""Exact native panel traces, including fractional edges and rotated glyph masks."""
from hashlib import sha256
import math

from . import glyph_paint, lanes_series, pixels, protocol, sampling
from .glyph_partition import HALVES


def _atom(fields, glyph):
    rect = tuple(map(float, fields[:4]))
    if len(rect) != 4 or not all(math.isfinite(x) for x in rect) or min(rect[2:]) <= 0:
        raise ValueError("invalid visual paint extent")
    color = tuple(map(int, fields[4:7]))
    if len(color) != 3 or min(color) < 0 or max(color) > 255:
        raise ValueError("invalid visual ink")
    mask = None
    if glyph:
        mask = bytes.fromhex(fields[7])
        if (not all(v.is_integer() for v in rect) or max(rect[2:]) > 256 or
                len(mask) != rect[2]*rect[3] or not any(mask)):
            raise ValueError("invalid visual glyph")
    return rect, color, mask


def _trace(request, value):
    size, paint = lanes_series._frame(value)
    # An oversized inline grid is allowed only for the gap frames. Full
    # un-clipped traces including the offscreen border are compared.
    if size[0] > (2048 if request.get("gap_labels") else 800) or size[1] > 600:
        raise ValueError("oversized visual panel")
    return size, _atoms(request, paint)


def _atoms(request, paint, *, minimum=5):
    fields = paint.split()
    words = glyph_paint._words(request)
    i, solids, atoms = 0, 0, []
    while i < len(fields):
        glyph = fields[i] == "G"
        count = 1
        if glyph:
            word = bytes.fromhex(fields[i+1])
            count = int(fields[i+2])
            if not 1 <= count <= 256 or not words[word]:
                raise ValueError("unexpected visual glyph run")
            words[word] -= 1
            i += 3
        else:
            solids += 1
        for _ in range(count):
            end = i + (8 if glyph else 7)
            atoms.append(_atom(fields[i:end], glyph))
            i = end
    if i != len(fields) or any(words.values()) or not minimum <= len(atoms) <= 512:
        raise ValueError("incomplete native visual trace")
    if request.get("order_labels") and (solids != 4+6*5 or len(atoms) != solids+6):
        raise ValueError("missing order frame border, background or digit ink")
    if request.get("gap_labels"):
        visible = [b for b in protocol.flatten(request["children"]) if b.get("paint_label")
                   and not b.get("visibility_hidden")]
        if len(visible) not in (3, 5) or solids != 4+5*len(visible):
            raise ValueError("missing gap frame border or digit ink")
    if request.get("reverse_labels"):
        children = [b for b in protocol.flatten(request["children"]) if "template" not in b]
        frame = request["context"]
        if (not children or not all(b.get("paint_label") and "fill_r" in b for b in children)
                or solids != len(children) + (4 if "stroke_r" in frame else 0)):
            raise ValueError("missing reverse panel decoration or label background")
    if request.get("intrinsic_gallery"):
        # Every panel owns a square stroke. Every visible atomic item
        # paints its own background and, for Ahem, one solid per word.
        expected = 4 + sum(1 + sum(k.startswith("word_") for k in b)
                           for b in request["children"] if not b.get("visibility_hidden"))
        if solids != expected:
            raise ValueError("missing panel decoration, background or Ahem ink")
    return atoms


def identical_glyphs(case, paint, target):
    """Validate identical raw traces independently, even beyond the first fractional fill."""
    if any(r.get("images") or r.get("backdrop") for r in (case, target)):
        raise ValueError("expected native glyph and solid commands only")
    atoms = _atoms(case, paint)
    if atoms != _atoms(target, paint) or not any(mask for _, _, mask in atoms):
        raise ValueError("inconsistent native glyph trace")
    # Require a visible opaque non-white rectangle, with no white overpaint
    # that might obscure it. Do not accept a match on a blank page.
    if any(rgb == (255, 255, 255) for _, rgb, _ in atoms) or not any(
            mask is None and min(x+w, 800)-max(x, 0) >= 2 and min(y+h, 600)-max(y, 0) >= 2
            for (x, y, w, h), rgb, mask in atoms):
        raise ValueError("unproven native glyph visibility")
    return dict(status="passed", comparison="identical native glyph masks and solid commands",
                commands=len(atoms), sha256=sha256(paint.encode()).hexdigest(), differing_pixels=0)


def half_cells(actual, expected):
    """Partition opaque fills without sampling or choosing edge ownership at 1x."""
    sampling.validate(actual)
    sampling.validate(expected)
    try:
        a, b = HALVES.cells(actual), HALVES.cells(expected)
    except ValueError:
        return None
    if not pixels.compare([], b, 1600, 1200)["differing_pixels"]:
        return None
    result = pixels.compare(a, b, 1600, 1200)
    if result["differing_pixels"]:
        # A half-cell difference need not produce a different center
        # sample. Keep ambiguous 1x coverage unsupported.
        return None
    return dict(status="passed", comparison="exact half-pixel solid cells",
                actual=actual, expected_rectangles=expected, differing_pixels=0)


def _overlap(a, b):
    x, y, w, h = a[0]
    l, t, u, v = b[0]
    return x < l+u and l < x+w and y < t+v and t < y+h


def _same(actual, expected):
    # Two adjacent nonintersecting paints commute. Do not sort by color,
    # discard invisible edges, resample masks or round fractional dimensions.
    if actual == expected:
        return True
    pending = list(expected)
    for atom in actual:
        if atom not in pending:
            return False
        index = pending.index(atom)
        if any(_overlap(atom, other) for other in pending[:index]):
            return False
        pending.pop(index)
    return not pending


def complete_text_frame(request, size, paint):
    # A fractional-height block may share its last pixel with the next
    # block. Retain the root background and verify every native glyph.
    context = request["context"]
    children = list(protocol.flatten(request["children"]))
    return (size[0] <= 800 and size[1] <= 600 and not request.get("backdrop") and
            not request.get("images") and glyph_paint.has_labels(request) and
            all("template" in b or b.get("paint_label") and not b.get("visibility_hidden") for b in children) and
            all("fill_"+k in context for k in "rgb") and
            list(map(float, paint.split()[:7])) == [0, 0, *size, *(context["fill_"+k] for k in "rgb")] and
            lanes_series._contained(paint, 600))


def compare(case, value, references):
    target = case.get("reference_case")
    if (not target or len(references) != 1 or references[0][0] != "ok" or
            protocol.request(0, case) == protocol.request(0, target)):
        return dict(status="failed", error="missing independent intrinsic visual reference")
    try:
        size, left = _trace(case, value)
        other, right = _trace(target, references[0][1])
    except (ValueError, OverflowError, IndexError) as error:
        return dict(status="failed", error=f"invalid intrinsic visual trace: {error}")
    # Equal outer dimensions preserve float shrink-wrapping, line breaks,
    # top alignment and the anchored out-of-flow counter on the common page.
    info = dict(comparison="exact native panel bounds, fills and glyph masks",
                frame_size=size, reference_size=other, commands=len(left),
                actual_sha256=sha256(value.encode()).hexdigest(),
                reference_sha256=sha256(references[0][1].encode()).hexdigest())
    if size != other:
        return info | dict(status="failed", error="different intrinsic panel dimensions")
    if not _same(left, right):
        return info | dict(status="failed", error="different intrinsic panel paint")
    return info | dict(status="passed", differing_pixels=0)
