"""Check the actual padded background and auto overlay against CSS and explicit line breaks."""
from math import isfinite
from . import visual_pixels


def _reference(plan, probes):
    w, h = plan["size"]
    if "breaks" not in plan:
        r, g, b = plan["fill"].to_bytes(3, "big")
        return f"1 R 0 0 {w} {h} {r} {g} {b}", h
    probe, = probes
    line = float(probe.split()[3])
    content = max(h, plan["breaks"] * line)
    # The match page forces vertical scrolling even if the line boxes fit.
    track = f"R {w-8} 0 8 {h} 240 240 240"
    thumb = f"R {w-8} 0 8 {h*h/content} 128 128 128"
    return f"2 {track} {thumb}", content


def compare(case, results, compare_metrics):
    first, *probes = results
    if first.count("|") != 2:
        return dict(status="failed", reason="missing native overlay paint")
    raw, metrics, stream = first.split("|")
    result = compare_metrics(case, [raw, *probes])
    plan = case["scroll_control"]
    target, content = _reference(plan, probes)
    w, h = plan["size"]
    values = list(map(float, metrics.split()))
    goal = [w, h, w, content, 0, content-h]
    if len(values) != 6 or not all(map(isfinite, values)):
        raise ValueError("invalid overlay metrics")
    consistent = all(abs(v-g) < .001 for v, g in zip(values, goal, strict=True))
    viewport = [0, 0, w, h]
    actual, a = visual_pixels.render(viewport, stream)
    expected, b = visual_pixels.render(viewport, target)
    result["scroll_ink"] = dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == expected,
                                theme="overlay-8px", metrics=values, metrics_match=consistent, viewport=viewport,
                                rectangles=a["rectangles"], control_rectangles=b["rectangles"],
                                relayout_steps=int("before" in case))
    if actual != expected or not consistent:
        result.update(status="failed", reason="scroll overlay or range differs")
    return result


def complete(case, ink, passed):
    plan = case.get("scroll_control")
    if not isinstance(plan, dict) or not isinstance(plan.get("size"), list) or len(plan["size"]) != 2:
        return False
    count = 2 if "breaks" in plan else 1
    metrics = ink.get("metrics")
    return (ink.get("theme") == "overlay-8px" and ink.get("relayout_steps") == int("before" in case) and
            isinstance(metrics, list) and len(metrics) == 6 and
            all(type(v) in (float, int) and isfinite(v) for v in metrics) and
            ink.get("viewport") == [0, 0, *plan["size"]] and
            (not passed or ink.get("metrics_match") is True) and
            all(isinstance(ink.get(key), list) and len(ink[key]) >= count and
                (not passed or len(ink[key]) == count) and
                all(isinstance(r, dict) and {"bounds", "rgb"} <= r.keys() for r in ink[key])
                for key in ("rectangles", "control_rectangles")))
