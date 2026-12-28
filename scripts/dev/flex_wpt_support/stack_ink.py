"""Require both the original paint-command assertions and complete rendered streams."""
from . import stack_ink_clip, stack_ink_control, visual_pixels


def _pair(view, stream, reference):
    actual, a = visual_pixels.render(view, stream)
    target, b = visual_pixels.render(view, reference)
    return dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == target,
                viewport=view, rectangles=a["rectangles"], control_rectangles=b["rectangles"],
                glyph_runs=a["glyph_runs"], control_glyph_runs=b["glyph_runs"])


def _check(paint, commands, prefix=""):
    labels = [c[0] for c in commands if c[0].isalpha()]
    count = sum(1 + int(c[0].startswith("#")) for c in commands if not c[0].isalpha())
    if not labels or paint[prefix+"glyph_runs"] != labels or len(paint[prefix+"rectangles"]) != count:
        raise ValueError("incomplete stack paint")


def _panel(actual, goal, stream, masks, clipped):
    size, commands = actual
    target, controls = goal
    reference = stack_ink_control.paint(controls, masks)
    view = [0, 0, max(size[0], target[0]), max(size[1], target[1])]
    # Long words overflow into other items and beyond the container.
    extent = [0, 0, max(c[1]+c[3] for c in commands+controls), max(c[2]+c[4] for c in commands+controls)]
    if clipped:
        clips, stream, visible = stack_ink_clip.split(stream, commands)
        other, reference, expected = stack_ink_clip.split(reference, controls)
    full = _pair(extent, stream, reference)
    _check(full, commands)
    _check(full, controls, "control_")
    if not clipped:
        return full
    panel = _pair(view, visible, expected)
    panel.update(unclipped=full, scissors=clips, control_scissors=other)
    panel["match"] &= full["match"] and clips == other
    return panel


def compare(case, answers, compare_layout):
    n, k = len(case["boxes"]), len(case["probes"])
    clipped = case["mode"] == "clip"
    if not n or not k or len(answers) != n+2*k+int(clipped):
        raise ValueError("missing stack layout, paint or atlas probes")
    geometry, streams = zip(*(row.split("|") for row in answers[:n]), strict=True)
    result = compare_layout(case, [*geometry, *answers[n:n+k], *answers[n+2*k:]])
    controls = [result["control"]] if case["mode"] == "list" else result["control"]
    masks = stack_ink_control.masks(case["probes"], answers[n+k:n+2*k])
    ink = [_panel(a, b, stream, masks, clipped)
           for a, b, stream in zip(result["actual"], controls, streams, strict=True)]
    if any(masks.values()):
        raise ValueError("unused stack word probes")
    result["stack_ink"] = ink
    if not all(p["match"] for p in ink):
        result.update(status="failed", reason="stack panel paint mismatch")
    return result
