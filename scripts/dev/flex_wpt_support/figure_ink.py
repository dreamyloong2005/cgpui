"""Retain geometry gates and compare actual drawing against independent controls."""
from hashlib import sha256

from . import flow_figure_control, flow_figure_digits, flow_figure_draws, protocol, reference_pixels


def compare(case, results, compare_boxes):
    box, = case["boxes"]
    (_, stream), = results
    layout, drawing, *text = stream.split("|")
    frames = protocol.rectangles(box, layout)
    result = compare_boxes(case, [frames])
    draws, images, rectangles = flow_figure_draws.observe(case, frames, drawing)
    native = reference_pixels.raster(rectangles)
    control = reference_pixels.raster(list(flow_figure_control.rectangles(case)))
    glyphs, labels = [], []
    if "labels" in case:
        raw, = text
        glyphs, labels = flow_figure_digits.apply(case, native, control, raw)
    elif text:
        raise ValueError("unexpected figure labels")
    matched = native == control and glyphs == labels
    result["figure_ink"] = dict(actual_sha256=sha256(native).hexdigest(), control_sha256=sha256(control).hexdigest(),
                                match=matched, draws=draws, images=images, glyphs=glyphs, control_glyphs=labels)
    if not matched:
        result.update(status="failed", reason="different figure paint or glyphs")
    return result
