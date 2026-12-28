"""Verify the retained document and fresh control from separate native paint streams."""
from collections import Counter
from hashlib import sha256

from . import flows_ink, pair_ink_source, protocol, reference_pixels, visual_pixels


def _text(boxes, layers, before, raw):
    *roots, stream = raw.split("|")
    frames = []
    for box, layout in zip(boxes, roots, strict=True):
        steps, bounds = layout.split(" ", 1)
        if int(steps) != len(before):
            raise ValueError("lost text panel relayout")
        frames.append(protocol.rectangles(box, bounds))
    pixels, report = visual_pixels.render([0, 0, 800, 1024], stream, text_spaces=True)
    items = [brush for layer in layers for brush in layer["ink"]]
    words = Counter(w for b in items for w in b.get("text", "").split())
    if words != Counter(w for run in report["glyph_runs"] for w in run.split()):
        raise ValueError("changed native text runs")
    colors = Counter((0, b["fill"]) for b in items if b["fill"] is not None)
    for b in items:
        if b["edges"]:
            edge, = {tuple(v) for v in b["edges"].values()}
            colors[edge] += 1
    if colors != Counter((r["border"], int(r["rgb"], 16)) for r in report["rectangles"]):
        raise ValueError("changed native panel brushes")
    return frames, pixels, report


def _solids(boxes, layers, before, results):
    frames, images, pixels = [], [], []
    top = 0
    inputs = pair_ink_source.trees(boxes, layers, before)
    for (roots, brushes, _), layer, (_, raw) in zip(inputs, layers, results, strict=True):
        bounds, draws, image, _ = flows_ink._observe(roots, brushes, raw)
        frames.append(bounds)
        if image:
            images.append(image)
        left = max(0, layer.get("align_right", 0) - bounds[0][2])
        pixels.extend([x+left, y+top, w, h, rgb] for x, y, w, h, rgb in draws)
        top += bounds[0][3] + layer["gap"]
    rgb = reference_pixels.raster(pixels, 1024)
    if rgb.count(255) == len(rgb):
        raise ValueError("empty paired paint")
    return frames, rgb, dict(width=800, height=1024, draws=pixels, images=images, sha256=sha256(rgb).hexdigest())


def compare(case, results, compare_boxes):
    subject, control = pair_ink_source.pages(case)
    glyphs = pair_ink_source.labels(subject[1])
    if glyphs != pair_ink_source.labels(control[1]):
        raise ValueError("incompatible paired surfaces")
    if glyphs:
        (_, first), (_, second) = results
        a, pixels, report = _text(*subject, first)
        b, target, reference = _text(*control, second)
    else:
        n = len(subject[0])
        a, pixels, report = _solids(*subject, results[:n])
        b, target, reference = _solids(*control, results[n:])
    result = compare_boxes(case, a + b)
    result["pair_ink"] = dict(subject=report, control=reference, match=pixels == target,
                              actual_sha256=report["sha256"], control_sha256=reference["sha256"],
                              relayout_steps=len(subject[2]))
    if pixels != target:
        result.update(status="failed", reason="different native paired paint")
    return result
