"""Independent one-line controls from reference widths and isolated text probes."""
from .position_style import px
from .reference_gutter_lines import frame


def goal(plan, probes):
    style = plan["style"]
    edge, (w, h) = frame(style)
    w = w if w is not None else plan["available"] - edge * 2
    slots = []
    for idx, s in enumerate(plan["items"]):
        if "probe" in s:
            width, height = probes[s["probe"]]
        else:
            width = px(s["width"])
            height = h if s.get("height") == "100%" else px(s.get("height", "0"))
        margin = float(s.get("margin-left", "0px").removesuffix("px"))
        if "height" in s and s["height"] != "100%":
            height = px(s["height"])
        slots.append((int(s.get("order", 0)), idx, width, height, margin))
    if h is None:
        h = max(slot[3] for slot in slots)
    free = w - sum(slot[2]+slot[4] for slot in slots)
    packing = style.get("justify-content", "start")
    if free < 0 or packing not in ("space-between", "space-around", "start"):
        raise ValueError("unsupported reference packing")
    step = (free / len(slots) if packing == "space-around" else
            free / (len(slots)-1) if packing == "space-between" else 0)
    x = edge + (step/2 if packing == "space-around" else 0)
    frames = [None] * len(slots)
    for _, index, width, height, margin in sorted(slots):
        s = plan["items"][index]
        align = s.get("align-self", style.get("align-items", "stretch"))
        if align not in ("center", "flex-end", "stretch"):
            raise ValueError("unknown reference alignment")
        x += margin
        dy = (h - height) / 2 if align == "center" else h - height if align == "flex-end" else 0
        frames[index] = [x, edge + dy, width, height]
        x += width + step
    return [[0, 0, w+edge*2, h+edge*2], *frames]


def compare(case, results):
    count = len(case["expected"])
    probes = []
    for group in results[count:]:
        (x, y, w, h), = group
        if x or y or min(w, h) <= 0:
            raise ValueError("invalid standalone label")
        probes.append((w, h))
    controls = [goal(plan, probes) for plan in case["expected"]]
    peak = max(abs(a - b) for actual, target in zip(results[:count], controls, strict=True)
               for rect, ref in zip(actual, target, strict=True) for a, b in zip(rect, ref, strict=True))
    return dict(status="passed" if peak <= .001 else "failed", actual=results[:count],
                control=controls, max_difference=peak, probes=probes)
