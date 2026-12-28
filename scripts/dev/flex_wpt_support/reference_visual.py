"""Native visual observations are evidence for review, never automated passes."""
from math import isfinite

from .reference_visual_source import panels


def collect(path, row, browser):
    review = row["review"]
    if row["type"] == "manual":
        return [dict(kind="unsupported", review=review,
                     reason="requires human interaction: " + review["mode"])]
    try:
        boxes, descriptions = panels(path, row, browser)
    except (ValueError, KeyError, TypeError) as exc:
        return [dict(kind="unsupported", review=review, reason=f"visual inspection: {exc}")]
    return [dict(kind="visual", name=path.name, review=review, boxes=boxes,
                 panels=descriptions, comparison="human-review-only")]


def _panel(description, frames, probes):
    host, *children = frames
    axis = int(description["axis"] == "y")
    items = []
    for i, (meta, rect) in enumerate(zip(description["items"], children, strict=True)):
        item = dict(meta, source_index=i, border_box=rect)
        if "baseline_probe" in item:
            probe, = probes[item["baseline_probe"]]
            item.update(baseline_y=rect[1] + probe[1], text_size=probe[2:])
        items.append(item)
    items.sort(key=lambda item: item["border_box"][axis])
    cursor = host[axis]
    gaps = []
    for item in items:
        box = item["border_box"]
        gaps.append(box[axis] - cursor)
        cursor = box[axis] + box[axis + 2]
    gaps.append(host[axis] + host[axis + 2] - cursor)
    return dict(host=host, axis=description["axis"], physical_order=items, edge_and_item_gaps=gaps)


def observe(case, frames):
    count = len(case["panels"])
    if not count or len(frames) != len(case["boxes"]):
        raise ValueError("missing visual observations")
    for group in frames:
        if any(len(r) != 4 or not all(map(isfinite, r)) or min(r[2:]) < 0 for r in group):
            raise ValueError("invalid visual geometry")
    observed = [_panel(panel, group, frames[count:])
                for panel, group in zip(case["panels"], frames[:count], strict=True)]
    return dict(status="unsupported", reason="native geometry recorded; visual inspection still required",
                actual=frames, observations=observed)
