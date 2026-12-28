"""Paint only the match page's own boxes, including its solid mock margins."""
from . import overflow_ink_source, scroll_fixed_ink_control
from .flow_overflow_area import _reverse
from .flow_overflow_boxes import border
from .position_style import px


def _area(root):
    child, = root["children"]
    css, style = root["style"], child["style"]
    edge = border(css)[0]
    pad = border(style)[0]
    size = [px(css[k]) for k in ("width", "height")]
    total = [px(style[k]) + 2*pad for k in ("width", "height")]
    x, y = [edge + (a-b if rev else 0) for a, b, rev in zip(size, total, _reverse(css), strict=True)]
    return [[0, 0, *(v+2*edge for v in size)], [x, y, *total]]


def attach(case, pairs, area=False):
    source, controls = [], []
    for a, b in pairs:
        source.append(list(overflow_ink_source.items(a)))
        cells = list(overflow_ink_source.items(b))
        frame = _area(b) if area else None
        controls.append(dict(items=cells, area=frame))
    if len(source) != len(case["boxes"]):
        raise ValueError("incomplete overflow controls")
    case.update(surface=dict(overflow=source), overflow_controls=controls)


def compose(plan, goal):
    items = [dict(i, depth=min(j, 1)) for j, i in enumerate(plan["items"])]
    frames = plan["area"] or goal
    if any("text" in item for item in items):
        frames = [goal[0]]
        for item, (x, y, w, h) in zip(items[1:], goal[1:], strict=True):
            pad = item["edges"]["top"][0]
            frames.append([x-pad, y-pad, w+2*pad, h+2*pad])
    if len(frames) != len(items):
        raise ValueError("missing overflow frames")
    control = dict(items=items, slots=range(len(items)), gutter=0)
    return list(scroll_fixed_ink_control.compose(control, frames))
