"""Preserve exact CSSOM companion checks and compare each painted scrollport."""
from . import flows_ink, overflow_ink_control, overflow_ink_labels, overflow_ink_radial
from . import scroll_fixed_ink_source, strip_ink


def compare(case, results, compare_boxes):
    sources = case["surface"]["overflow"]
    layouts, drawings = [], []
    n = len(sources)
    for box, items, (_, raw) in zip(case["boxes"], sources, results[:n], strict=True):
        fields = raw.split("|")
        tree = scroll_fixed_ink_source.styled(box, items)
        frames, draws, _, _ = flows_ink._observe([tree], items, "|".join(fields[:2]))
        layouts.append(frames)
        drawings.append((draws, fields))
    result = compare_boxes(case, layouts)
    probes = iter(raw for _, raw in results[n:])
    ink = []
    for items, plan, frames, goal, (draws, fields) in zip(
            sources, case["overflow_controls"], layouts, case["expected"], drawings, strict=True):
        cells = plan["items"]
        rects = overflow_ink_control.compose(plan, goal)
        if "radial" in items[-1]:
            _, drawing, pixels = fields
            pair = overflow_ink_radial.compare(items, cells, frames, goal, drawing, pixels)
        elif "text" in items[-1]:
            _, _, labels = fields
            pair = overflow_ink_labels.compare(items, cells, goal, draws, rects, labels, probes)
        else:
            if len(fields) != 2:
                raise ValueError("extra overflow fields")
            pair = strip_ink._local(draws, rects)
        pair.setdefault("glyph_runs", [])
        pair.setdefault("control_glyph_runs", [])
        ink.append(dict(pair, rectangles=draws, control_rectangles=rects))
    if next(probes, None) is not None:
        raise ValueError("extra overflow probe")
    result["overflow_ink"] = ink
    if not ink or not all(pair["match"] for pair in ink):
        result.update(status="failed", reason="overflow panel paint mismatch")
    return result
