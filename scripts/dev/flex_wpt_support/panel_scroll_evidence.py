"""Check that reported scroll ink has both paints, matching runs and effective clips."""
from collections import Counter
from math import isfinite


def _vector(values, length):
    return isinstance(values, list) and len(values) == length and all(
        type(v) in (float, int) and isfinite(v) for v in values)


def _rectangles(panel):
    if not _vector(panel.get("viewport"), 4) or min(panel["viewport"][2:]) <= 0:
        return False
    for key in ("rectangles", "control_rectangles"):
        records = panel.get(key)
        if not isinstance(records, list) or not records or not all(_vector(r, 5) for r in records):
            return False
    return True


def _labels(items, runs):
    if not isinstance(items, list) or not items or not all(isinstance(i, dict) for i in items):
        return False
    words = [item["text"] for item in items if "text" in item]
    return (isinstance(runs, list) and all(isinstance(s, str) and s for s in runs + words)
            and Counter(runs) == Counter(words))


def matrix(panel, source, target):
    return (isinstance(source, dict) and isinstance(target, dict) and "delta" in target and
            _rectangles(panel) and _vector(panel.get("clip"), 4) and min(panel["clip"][2:]) > 0 and
            _vector(panel.get("control_offset"), 2) and _labels(source.get("items"), panel.get("glyph_runs")) and
            _labels(target.get("items"), panel.get("control_glyph_runs")) and bool(panel["glyph_runs"]))


def overflow(panel, source, target):
    if not (isinstance(target, dict) and _rectangles(panel) and
            _labels(source, panel.get("glyph_runs")) and _labels(target.get("items"), panel.get("control_glyph_runs"))
            and type(panel.get("differing_pixels")) is int and panel["differing_pixels"] >= 0 and
            panel.get("match") == (panel["differing_pixels"] == 0)):
        return False
    if "radial" not in source[-1]:
        return "radial" not in target["items"][-1]
    draw = panel.get("draw")
    width, height = panel["viewport"][2:]
    return (isinstance(draw, dict) and _vector(draw.get("bounds"), 4) and draw.get("clip") == panel["viewport"] and
            panel.get("radial_pixels") == width*height and panel.get("radial") == source[-1]["radial"] and
            "radial" in target["items"][-1] and panel.get("control_radial") == target["items"][-1]["radial"])
