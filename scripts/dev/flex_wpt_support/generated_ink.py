"""Check all authored strips and their isolated reference runs alongside exact geometry."""
from collections import Counter

from . import generated_ink_control, generated_ink_stream, protocol


def _panel(items, cells, frames, goal, stream, probes):
    # Capture visible overflow, including an unbreakable word in a narrow
    # float. Some undecorated controls assert just the label origin.
    bounds = [r for r in frames + goal if len(r) == 4]
    viewport = [0, 0, max(x+w for x, _, w, _ in bounds), max(1, max(y+h for _, y, _, h in bounds))]
    commands, images = generated_ink_stream.observe(items, frames, stream)
    actual, a = generated_ink_stream.render(viewport, frames, commands)
    masks = generated_ink_control.paint(cells, goal, probes)
    target, b = generated_ink_stream.render(viewport, goal, masks)
    words = [word for i in items if i.get("text")
             for word in (i["text"].split() if i.get("split") else [i["text"]])]
    if Counter(a["glyph_runs"]) != Counter(words):
        raise ValueError("missing or different generated labels")
    return dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == target,
                viewport=viewport, rectangles=a["rectangles"], control_rectangles=b["rectangles"],
                glyph_runs=a["glyph_runs"], control_glyph_runs=b["glyph_runs"], images=images)


def compare(case, results, compare_boxes):
    frames, streams = [], []
    panels = case["surface"]["generated"]
    n = len(case["boxes"])
    for box, (_, raw) in zip(case["boxes"], results[:n], strict=True):
        if len(frames) < len(panels):
            raw, ink = raw.split("|")
            streams.append(ink)
        frames.append(protocol.rectangles(box, raw))
    result = compare_boxes(case, frames)
    probes = iter(raw for _, raw in results[n:])
    groups = zip(panels, case["generated_controls"], result["actual"], result["control"], streams, strict=True)
    ink = [_panel(*args, probes) for args in groups]
    if next(probes, None) is not None:
        raise ValueError("extra isolated run")
    result["generated_ink"] = ink
    if not all(i["match"] for i in ink):
        result.update(status="failed", reason="generated panel paint mismatch")
    return result
