"""Verify the original geometry plus native label and independent control coverage."""
from . import line_runs_ink_control as controls, line_runs_ink_widgets as widgets
from . import protocol, visual_pixels


def _render(panel, stream, viewport):
    pixels, evidence = visual_pixels.render(viewport, stream, expanded_strokes=True, text_spaces=True)
    runs = [word for item in panel["items"] if item["text"] for word in item["text"].split("\0")]
    if not runs or sorted(evidence["glyph_runs"]) != sorted(runs) or not evidence["rectangles"]:
        raise ValueError("missing background or native glyphs")
    return pixels, evidence


def _compare(subject, target, live, other):
    view = [0, 0, 800, 600]
    actual, a = _render(subject, live, view)
    expected, b = _render(target, other, view)
    return dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == expected,
                viewport=view, glyph_runs=a["glyph_runs"], control_glyph_runs=b["glyph_runs"],
                rectangles=a["rectangles"], control_rectangles=b["rectangles"])


def compare(case, results, compare_boxes):
    if case["comparison"] == "indefinite-height-label":
        from . import line_runs_ink_clip
        return line_runs_ink_clip.compare(case, results, compare_boxes)
    subjects, targets = case["surface"]["line_runs"], case["line_runs_controls"]
    count = len(subjects)
    frames, streams = [], []
    for tree, (_, raw) in zip(case["boxes"], results, strict=True):
        layout, *ink = raw.split("|")
        frames.append(protocol.rectangles(tree, layout))
        streams.append(ink)
    result = compare_boxes(case, frames)
    probes = streams[count:]
    details = []
    for i, (panel, target) in enumerate(zip(subjects, targets, strict=True)):
        live, = streams[i]
        if case["comparison"] == "multiline-table-labels":
            other = controls.table(target, result["actual"][i], probes)
        elif any("widget" in item for item in panel["items"]):
            live, other = widgets.streams(live, frames[i], probes, result["control"])
        else:
            other = controls.rows(target, result["control"], probes)
        details.append(_compare(panel, target, live, other))
    if any(probes[j] for j in case.get("line_runs_struts", [])):
        raise ValueError("visible blank table strut")
    if not details or not all(item["match"] for item in details):
        result.update(status="failed", reason="different native line pixels")
    return dict(result, line_runs_ink=details)
