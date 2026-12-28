"""Compare complete, isolated labelled rows in addition to strict geometry."""
from . import protocol, row_ink_control, visual_pixels


def compare(case, results, compare_boxes):
    frames, streams = [], []
    n = len(case["surface"]["labels"])
    limit = len(case["boxes"])
    for box, (_, value) in zip(case["boxes"][:n], results[:n], strict=True):
        layout, stream = value.split("|")
        frames.append(protocol.rectangles(box, layout))
        streams.append(stream)
    measurements = [protocol.rectangles(box, value)
                    for box, (_, value) in zip(case["boxes"][n:], results[n:limit], strict=True)]
    result = compare_boxes(case, frames + measurements)
    probes = iter(value for _, value in results[limit:])
    details = []
    for observed, source, fixed, panel, stream in zip(frames, case["surface"]["labels"],
            result["control"] if measurements else case["expected"], case["row_controls"], streams, strict=True):
        # Use one capture large enough for both sets of overflowing items.
        w = max(x + width for x, _, width, _ in observed + fixed)
        h = max(y + height for _, y, _, height in observed + fixed)
        viewport = [0, 0, w, h]
        control = row_ink_control.stream(panel, fixed, probes, result.get("probes", []))
        actual, a = visual_pixels.render(viewport, stream)
        other, b = visual_pixels.render(viewport, control)
        runs = [i["text"] for i in source["items"] if "ahem" not in i]
        if a["glyph_runs"] != runs or b["glyph_runs"] != a["glyph_runs"]:
            raise ValueError("missing native word")
        details.append(dict(actual_sha256=a["sha256"], control_sha256=b["sha256"],
                            glyph_runs=a["glyph_runs"], viewport=viewport, match=actual == other))
        if actual != other:
            result.update(status="failed", reason="labelled row paint mismatch")
    if next(probes, None) is not None or not details:
        raise ValueError("invalid word probe count")
    result["row_ink"] = details
    return result
