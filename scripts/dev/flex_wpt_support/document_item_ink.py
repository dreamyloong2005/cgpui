"""Compare independently placed document images and all previous geometry checks."""
from . import document_item_ink_checks, document_item_ink_control, document_item_ink_text, protocol, visual_pixels


def _image(case, index, frames, stream, extra):
    mode = case["surface"]["document_item"]
    clusters = None
    if mode == "quirks":
        raw, = extra
        stream, clusters = document_item_ink_text.label(stream, raw, case["text"])
    elif mode not in ("iframe", "editor") and extra:
        raise ValueError("unexpected document evidence")
    if index and mode in ("iframe", "columns", "quirks"):
        stream = document_item_ink_control.place(case, frames, stream)
    pixels, report = visual_pixels.render([0, 0, 800, 1024], stream)
    if clusters:
        report["clusters"] = clusters
    document_item_ink_checks.check(case, index, report, extra, frames)
    return pixels, report


def compare(case, results, compare_boxes):
    frames, panels = [], []
    for box, (_, raw) in zip(case["boxes"], results, strict=True):
        layout, stream, *extra = raw.split("|")
        bounds = protocol.rectangles(box, layout)
        panels.append(_image(case, len(frames), bounds, stream, extra))
        frames.append(bounds)
    if case["surface"]["document_item"] == "iframe":
        panels.append(_image(case, 1, [], "", []))
    (actual, a), (target, b) = panels
    result = compare_boxes(case, frames)
    result["document_item_ink"] = dict(actual_sha256=a["sha256"], control_sha256=b["sha256"],
                                        match=actual == target, bounds=frames, subject=a, control=b)
    if actual != target:
        result.update(status="failed", reason="different document item paint")
    return result
