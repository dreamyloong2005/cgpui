"""Composite the renderer's actual glyph atlas uploads with CGPUI paint.

The two native trees are independent. Neither side is given glyph IDs,
font metrics or rectangles from Chromium or the other diagram.
"""
from collections import Counter
from hashlib import sha256
import math
import re

from . import boxes, pixels, protocol, reference, sampling
from .glyph_partition import render_pair

WIDTH, HEIGHT = 800, 600


def label(text, style):
    text = re.sub(r"[ \t\n\r\f]+", " ", text.strip(reference.SPACE))
    if style.get("direction") == "rtl" and re.fullmatch(r"[A-Za-z0-9]", text):
        run = label(text, {k: v for k, v in style.items() if k != "direction"})
        return run | {"rtl_word": True}
    if (not re.fullmatch(r"[A-Za-z0-9]+(?:[ -][A-Za-z0-9]+)*\.?|,", text) or len(text) > 64 or
            style.get("font-family", "") not in ("", "monospace") or
            (style.get("default_family", "") and
             (not isinstance(style["default_family"], str) or len(style["default_family"].encode()) > 256)) or
            style.keys() & {"white-space", "word-break", "direction", "writing-mode",
                            "font-weight", "text-orientation", "font-style", "letter-spacing"}):
        raise ValueError("unsupported native glyph run")
    em = boxes.px(style.get("font-size", "16px"))
    if not 0 < em <= 128:
        raise ValueError("unsupported native glyph size")
    box = dict(paint_label=True, text_em=em, monospace="font-family" in style)
    if style.get("default_family"):
        box["default_family"] = style["default_family"]
    if "line-height" in style:
        box["line_height"] = boxes.px(style["line-height"])
        if box["line_height"] <= 0:
            raise ValueError("unsupported label line height")
    return box | {f"text_char_{i}": ord(c) for i, c in enumerate(text)}


def vertical_leaf(node, style, parent):
    """Latin text in an orthogonal Grid item. Native layout determines wrapping."""
    mode = style.get("writing-mode")
    if (mode not in ("vertical-lr", "vertical-rl") or "writing-mode" in parent or
            style.get("font-family", "").lower() == "ahem" or "image" in node or
            not node["text"].strip(reference.SPACE)):
        return None
    if (style.get("display", "block") != "block" or style.get("position") not in (None, "absolute")
            or parent.get("display") not in ("grid", "inline-grid")
            or "direction" in parent or "direction" in style
            or style.get("position") == "absolute" and "position" not in parent):
        raise ValueError("unsupported vertical text context")
    font = dict(style)
    del font["writing-mode"]
    box = boxes.dimensions(style) | label(node["text"], font)
    box["declarations"] = ";".join(filter(None, (box["declarations"], "writing-mode:" + mode)))
    box.update(vertical=True, vertical_rl=mode == "vertical-rl")
    return box


def _labels(case):
    for child in protocol.flatten(case.get("children", [])):
        if child.get("paint_label"):
            yield child


def has_labels(case):
    return any(_labels(case))


def _words(case):
    bag = Counter()
    for child in _labels(case):
        if child.get("visibility_hidden"):
            continue
        s = bytearray()
        while (key := f"text_char_{len(s)}") in child:
            s.append(child[key])
        if not s:
            raise ValueError("empty native label")
        words = bytes(s).split()
        count = child.get("visible_words", len(words))
        if type(count) is not int or not 0 <= count <= len(words):
            raise ValueError("invalid visible word count")
        bag.update(words[:count])
    return bag


def _mask(frame, fields, scale):
    x, y = map(float, fields[:2])
    w, h, *rgb = map(int, fields[2:7])
    mask = bytes.fromhex(fields[7])
    if (len(mask) != w*h or not (0 < w <= 256 and 0 < h <= 256)
            or not all(0 <= c <= 255 for c in rgb)
            or not all(math.isfinite(v) and abs(v) < 2**31 for v in (x, y))):
        raise ValueError("invalid native glyph mask")
    if not x.is_integer() or not y.is_integer():
        raise ValueError("fractional native glyph quad")
    x, y = int(x), int(y)
    for row in range(max(0, -y), min(h, HEIGHT-y)):
        for col in range(max(0, -x), min(w, WIDTH-x)):
            a = mask[row*w+col]
            if not a:
                continue
            for dy in range(scale.y):
                offset = 3 * (((y+row)*scale.y + dy) * WIDTH + x+col) * scale.x
                for dx in range(scale.x):
                    for i, c in enumerate(rgb, offset + 3*dx):
                        frame[i] = (frame[i] * (255-a) + c * a + 127) // 255
    return any(mask)


def _solid(case, frame, rectangles, scale):
    width = WIDTH * scale.x
    # This stream contains only opaque solid rectangles (including
    # expanded square strokes) between glyph runs. An integer border
    # must not disable subpixel sampling on a different item's fill.
    coverage = sampling.sample(scale.cells(rectangles))
    for l, t, r, b, color in pixels._clip(coverage, width, HEIGHT*scale.y):
        row = bytes(color) * (r-l)
        for y in range(t, b):
            start = (y*width + l)*3
            frame[start:start+len(row)] = row


def _render(case, data, scale):
    if not data or case.get("images"):
        raise ValueError("missing native glyph diagram or unsupported texture")
    frame = bytearray([255]) * (3 * WIDTH * HEIGHT * scale.x * scale.y)
    bag = _words(case)
    solid = list(case.get("backdrop", []))
    fields = data.split()
    masks = []
    glyphs = runs = i = 0
    while i < len(fields):
        if fields[i] != "G":
            solid.append(list(map(float, fields[i:i+7])))
            i += 7
            continue
        _solid(case, frame, solid, scale)
        solid.clear()
        word = bytes.fromhex(fields[i+1])
        n = int(fields[i+2])
        if not 0 < n <= 256 or bag[word] <= 0:
            raise ValueError("unexpected native glyph run")
        bag[word] -= 1
        i += 3
        visible = False
        if scale.x > 1 and scale.y == 1:
            masks.append(" ".join(fields[i-3:i+8*n]))
        for _ in range(n):
            visible |= _mask(frame, fields[i:i+8], scale)
            i += 8
        if not visible:
            raise ValueError("empty native glyph run")
        glyphs += n
        runs += 1
    _solid(case, frame, solid, scale)
    if any(bag.values()):
        raise ValueError("missing native glyph runs")
    summary = dict(runs=runs, glyphs=glyphs, sha256=sha256(frame).hexdigest())
    if masks:
        summary["mask_sha256"] = sha256("\n".join(sorted(masks)).encode()).hexdigest()
    return frame, summary


def compare(case, value, references):
    target = case.get("reference_case")
    if (not target or len(references) != 1 or references[0][0] != "ok" or
            protocol.request(0, target) == protocol.request(0, case)):
        return dict(status="failed", error="missing independent glyph reference")
    if any(k in case for k in ("float_tile", "positioned_tile", "held_tile", "stack_tile")):
        return dict(status="unsupported", reason="tiled native glyph comparison")
    identical = (case.get("context", {}).get("grid_profile") == 1 and value == references[0][1]
                 and not any(r.get("backdrop") or r.get("images") for r in (case, target)))
    try:
        scale, (actual, left), (expected, right) = render_pair(_render, case, value, target, references[0][1])
    except (ValueError, IndexError, OverflowError) as e:
        if str(e).startswith("fractional paint ") and identical:
            from .lanes_visual_paint import identical_glyphs
            try:
                return identical_glyphs(case, value, target)
            except (ValueError, IndexError, OverflowError) as error:
                return dict(status="unsupported", reason=str(error))
        if str(e).startswith("fractional "):
            return dict(status="unsupported", reason=str(e))
        return dict(status="failed", error=f"invalid glyph trace: {e}")
    if expected.count(255) == len(expected):
        return dict(status="failed", error="empty glyph reference")
    outcome = dict(comparison="1x native glyph coverage", actual=left, reference_paint=right)
    if scale.name:
        outcome["comparison"] += f", exact {scale.name} cells"
    if actual == expected:
        if left.get("mask_sha256") != right.get("mask_sha256"):
            return outcome | dict(status="failed", error="different native masks on a horizontal partition")
        # A horizontal lattice samples rather than partitions vertical
        # edges. If the traces are identical, also validate every command
        # at its original precision, including unsampled fractional rows.
        if identical and scale.x > 1 and scale.y == 1:
            from .lanes_visual_paint import identical_glyphs
            try:
                trace = identical_glyphs(case, value, target)
            except (ValueError, IndexError, OverflowError) as error:
                return dict(status="unsupported", reason=str(error))
            return outcome | {"coverage_method": outcome["comparison"]} | trace
        return outcome | dict(status="passed", differing_pixels=0)
    count, first = 0, None
    for i in range(0, len(expected), 3):
        if actual[i:i+3] == expected[i:i+3]:
            continue
        if not count:
            first = dict(x=(i//3 % (WIDTH*scale.x))/scale.x, y=(i//3 // (WIDTH*scale.x))/scale.y,
                         actual=list(actual[i:i+3]),
                         expected=list(expected[i:i+3]))
        count += 1
    return outcome | {"status": "failed", scale.difference: count, "first_difference": first}
