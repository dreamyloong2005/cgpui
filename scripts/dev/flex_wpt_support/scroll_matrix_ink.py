"""Require geometry and the two independently clipped scrollport images to match."""
from . import protocol, scroll_matrix_ink_control as control, scroll_matrix_ink_stream as stream


def _panel(subject, plan, frames, drawing, labels, probes):
    rects, clip = stream.borders(subject, frames, drawing)
    masks = {i["text"]: next(probes, "") for i in subject["items"]}
    if len(masks) != len(subject["items"]):
        raise ValueError("ambiguous matrix digits")
    target_rects, target_clip, offset, words = control.paint(plan, masks)
    viewport = [0, 0, max(frames[0][2], plan["size"][2]), max(frames[0][3], plan["size"][3])]
    actual, a, runs = stream.image(viewport, subject["items"], rects, clip, labels)
    atlas = " ".join([str(len(words)), *words])
    target, b, digits = stream.image(viewport, plan["items"], target_rects, target_clip, atlas)
    return dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == target,
                viewport=viewport, clip=clip, control_clip=target_clip, control_offset=offset,
                rectangles=rects, control_rectangles=target_rects, glyph_runs=runs, control_glyph_runs=digits,
                visible_glyphs=a["glyph_runs"], control_visible_glyphs=b["glyph_runs"])


def compare(case, results, compare_boxes):
    n = len(case["boxes"])
    frames, streams = [], []
    for box, (_, raw) in zip(case["boxes"], results[:n], strict=True):
        layout, drawing, labels = raw.split("|")
        frames.append(protocol.rectangles(box, layout))
        streams.append((drawing, labels))
    result = compare_boxes(case, frames)
    probes = iter(raw for _, raw in results[n:])
    panels = zip(case["surface"]["scroll_matrix"], case["scroll_matrix_controls"], frames, streams, strict=True)
    ink = [_panel(a, b, rects, *parts, probes) for a, b, rects, parts in panels]
    if not ink or next(probes, None) is not None:
        raise ValueError("invalid matrix digit probes")
    result["scroll_matrix_ink"] = ink
    if not all(item["match"] for item in ink):
        result.update(status="failed", reason="scroll matrix paint mismatch")
    return result
