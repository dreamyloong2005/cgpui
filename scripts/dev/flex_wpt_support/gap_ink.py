"""Check gap geometry and native background and label paint independently."""
from . import gap, gap_ink_control, protocol, visual_pixels


def compare(case, results):
    n = len(case["boxes"])
    layout, stream = results[0][1].split("|")
    frames = [protocol.rectangles(case["boxes"][0], layout)]
    frames.extend(protocol.rectangles(box, raw)
                  for box, (_, raw) in zip(case["boxes"][1:], results[1:n], strict=True))
    result = gap.compare(case, frames)
    if "control_frames" not in result:
        return result
    control_frames = result["control_frames"]
    probes = (raw for _, raw in results[n:])
    control = gap_ink_control.stream(case["expected"]["control"], control_frames, probes)
    view = [0, 0, *(max(control_frames[0][i], frames[0][0][i]) for i in (2, 3))]
    actual, a = visual_pixels.render(view, stream)
    expected, b = visual_pixels.render(view, control)
    if a["glyph_runs"] != b["glyph_runs"]:
        raise ValueError("different gap label runs")
    result["gap_ink"] = dict(actual_sha256=a["sha256"], control_sha256=b["sha256"],
                            glyph_runs=a["glyph_runs"], viewport=view, match=actual == expected)
    if actual != expected:
        result.update(status="failed", reason="gap paint mismatch")
    return result
