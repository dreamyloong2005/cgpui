"""Retain text/line assertions and compare the actual final anonymous paint."""
from . import anonymous, visual_pixels


def compare(case, answer):
    bounds, actual, joined, split = answer.split("|")
    result = anonymous.compare(case, bounds)
    lines = case["expected"]
    if len(lines) not in (1, 2):
        raise ValueError("unsupported anonymous line count")
    view = [0, 0, 784, 96]
    a, source = visual_pixels.render(view, actual, text_spaces=True)
    b, target = visual_pixels.render(view, joined if len(lines) == 1 else split, text_spaces=True)
    same = a == b and source["glyph_runs"] == result["actual"] and target["glyph_runs"] == lines
    result["runs_ink"] = dict(actual_sha256=source["sha256"], control_sha256=target["sha256"],
                              match=same, viewport=view, glyph_runs=source["glyph_runs"],
                              control_glyph_runs=target["glyph_runs"])
    if not same:
        result.update(status="failed", reason="different anonymous text paint")
    return result
