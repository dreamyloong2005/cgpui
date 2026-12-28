"""Verify native float paint in addition to clearance and box checks."""
from . import floats_ink_control, floats_ink_viewport, protocol, self_ink_stream


def _panel(items, cells, frames, goal, stream, probes):
    # Include overflowing table columns, not just the float's used width.
    rects = frames + goal
    view = [0, 0, max(x+w for x, _, w, _ in rects), max(y+h for _, y, _, h in rects)]
    actual, a = self_ink_stream.image(view, self_ink_stream.actual(stream, items, 0, 0))
    target, b = self_ink_stream.image(view, floats_ink_control.paint(cells, goal, probes))
    words = [w for i in items for w in i.get("text", "").split()]
    if a["glyph_runs"] != words or b["glyph_runs"] != words or not a["rectangles"] or not b["rectangles"]:
        raise ValueError("incomplete float panel")
    return dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == target,
                viewport=view, rectangles=a["rectangles"], control_rectangles=b["rectangles"],
                glyph_runs=a["glyph_runs"], control_glyph_runs=b["glyph_runs"])


def compare(case, results, compare_boxes):
    source, target = case["surface"]["floats"], case["floats_controls"]
    total = len(case["boxes"])
    frames, streams = [], []
    for box, (_, raw) in zip(case["boxes"], results[:total], strict=True):
        if len(frames) < len(source):
            raw, stream = raw.split("|")
            streams.append(stream)
        frames.append(protocol.rectangles(box, raw))
    result = compare_boxes(case, frames)
    probes = iter(raw for _, raw in results[total:])
    if case["comparison"] == "float-viewport":
        if target != [[]] or case["expected"] or len(streams) != 1:
            raise ValueError("not a blank control")
        ink = [floats_ink_viewport.capture(streams[0], source[0], frames[0])]
    else:
        goals = ([result["control"]] if case["comparison"] == "float-context" else
                 [[r[:4] for r in panel] for panel in case["expected"]])
        rows = zip(source, target, frames[:len(source)], goals, streams, strict=True)
        ink = [_panel(*row, probes) for row in rows]
    if not ink or next(probes, None) is not None:
        raise ValueError("wrong float panel or isolated word count")
    result["floats_ink"] = ink
    if not all(p["match"] for p in ink):
        result.update(status="failed", reason="float panel paint mismatch")
    return result
