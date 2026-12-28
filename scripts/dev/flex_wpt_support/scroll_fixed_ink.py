"""Retain every physical metric and additionally compare clipped border-box ink."""
from . import scroll_fixed_ink_source as source, scroll_fixed_ink_control as control
from . import flows_ink, strip_ink, scroll_cross_ink


def attach(case, test, target):
    subjects, controls = [], []
    if any(n.get("text") for root in test.roots for n in source._nodes(root)):
        return
    for i, gutter in enumerate(case["scroll_gutters"]):
        j = i % len(test.roots)
        a, b = test.roots[j], target.roots[j]
        if a["style"].get("display") not in ("flex", "inline-flex"):
            a, b = a["children"][0], b["children"][0]
        items = list(source.items(a))
        subjects.append(items)
        controls.append(control.plan(b, len(items), gutter))
    if len(subjects) != len(case["boxes"]):
        raise ValueError("missing scroll environment")
    case.update(surface=dict(scroll_fixed=subjects), scroll_fixed_controls=controls)


def compare(case, results, compare_boxes):
    layouts, panels = [], []
    for (trees, items), (_, raw) in zip(source.scenes(case), results, strict=True):
        frames, draws, _, steps = flows_ink._observe(trees, items, raw)
        if case["comparison"] == "scroll-strips":
            frames = scroll_cross_ink.remove_underlay(trees[-1], frames, draws)
        layouts.append(frames)
        panels.append((draws, steps))
    verdict = compare_boxes(case, layouts)
    ink = []
    goals = [case["expected"]] if case["comparison"] == "scroll-reveal" else case["expected"]
    for (a, steps), plan, frames in zip(panels, case["scroll_fixed_controls"], goals, strict=True):
        target = plan["stripes"] if "stripes" in plan else list(control.compose(plan, frames))
        ink.append(dict(strip_ink._local(a, target), rectangles=a, control_rectangles=target, relayout_steps=steps))
    verdict["scroll_fixed_ink"] = ink
    if not ink or not all(v["match"] for v in ink):
        verdict.update(status="failed", reason="scrollport and reference paint differ")
    return verdict
