"""Require native flow geometry, complete mutation history and matching panel pixels."""
from . import label_flow_ink_control, protocol, visual_pixels


def _compare(source, strips, plan, fixed, observed, stream, probes):
    expected = label_flow_ink_control.stream(strips, plan, fixed, probes)
    view = [0, 0, max(x+w for x, _, w, _ in fixed + observed),
            max(y+h for _, y, _, h in fixed + observed)]
    actual, a = visual_pixels.render(view, stream)
    control, b = visual_pixels.render(view, expected)
    words = [s for item in source["items"] if "ahem" not in item for s in item["text"].split()]
    if a["glyph_runs"] != words or sorted(words) != sorted(b["glyph_runs"]):
        raise ValueError("missing or unrelated label glyphs")
    if plan["back"]:
        # The red negative-z indicator must actually be painted, then hidden.
        if not a["rectangles"]:
            raise ValueError("missing background paint")
        back = a["rectangles"][0]
        if back["bounds"] != observed[-1] or back["rgb"] != f'{source["items"][-1]["fill"]:06x}':
            raise ValueError("missing positioned error indicator")
    return dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == control,
                viewport=view, glyph_runs=words, control_glyph_runs=b["glyph_runs"],
                rectangles=a["rectangles"], control_rectangles=b["rectangles"])


def compare(case, results, compare_boxes):
    panels = case["surface"]["label_flow"]
    steps = 1 + len(case["during"]) if "before" in case else 0
    count = len(case["boxes"])
    frames, streams = [], []
    for i, (box, (_, raw)) in enumerate(zip(case["boxes"], results[:count], strict=True)):
        if i < len(panels):
            geometry, stream = raw.split("|")
            completed, raw = geometry.split(" ", 1)
            if int(completed) != steps:
                raise ValueError("incomplete live Flex updates")
            streams.append(stream)
        frames.append(protocol.rectangles(box, raw))
    result = compare_boxes(case, frames)
    probes = iter(raw for _, raw in results[count:])
    groups = zip(panels, case["label_flow_controls"], case["expected"], result["control"],
                 frames[:len(panels)], streams, strict=True)
    details = [dict(_compare(*group, probes), relayout_steps=steps) for group in groups]
    if not details or next(probes, None) is not None:
        raise ValueError("unexpected label atlas count")
    if not all(p["match"] for p in details):
        result.update(status="failed", reason="labelled flow panel paint mismatch")
    return dict(result, label_flow_ink=details)
