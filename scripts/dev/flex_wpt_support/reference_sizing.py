"""Auto main-size min/max cases with definite floated or stacked controls."""
import re

from .position_style import px
from .reference_blocks import BODY_WIDTH
from .reference_strips_source import geometry, read
from .reference_strips_viewport import flow
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-sizing-(?:horiz|vert)-001\.xhtml")


def _subject(host):
    if host["style"].get("display") != "flex":
        raise ValueError("missing flex host")
    vertical = host["style"].get("flex-direction", "row") == "column"
    box, visual, margins = geometry(host, root=True)
    if not vertical:
        box["available_width"] = BODY_WIDTH
    children, keys = [], []
    for item in host["children"]:
        child, (color, border), _ = geometry(item)
        if not color or border or color in keys:
            raise ValueError("ambiguous strip item")
        keys.append(color)
        children.append(child)
    return dict(box, children=children), (visual, margins), keys, vertical


def _control(host, keys, vertical):
    box, visual, margins = geometry(host, control=True, root=True)
    if vertical != (host["style"].get("float") == "left"):
        raise ValueError("different control orientation")
    left, top = box["border_left"], box["border_top"]
    x, y = left, top
    width = box.get("width", BODY_WIDTH - left - box["border_right"])
    available = width
    items = host["children"]
    if len(items) == 1 and not vertical:
        # The overflow control uses a wider anonymous wrapper to keep the
        # fixed floats on one line. The host border still has its own width.
        wrapper, = items
        if wrapper["style"].keys() != {"width", "height"}:
            raise ValueError("unexpected control wrapper")
        available = px(wrapper["style"]["width"])
        items = wrapper["children"]
    frames = {}
    for item in items:
        s = item["style"]
        if (item["children"] or s.get("float") != (None if vertical else "left")
                or s.keys() - {"float", "background", "width", "height"} or s["background"] in frames):
            raise ValueError("unsupported auto sizing control")
        w, h = px(s["width"]), px(s["height"])
        frames[s["background"]] = [x, y, w, h]
        if vertical:
            y += h
        else:
            x += w
    if x - left > available or not frames.keys() <= set(keys):
        raise ValueError("unexpected control wrap or paint")
    height = box.get("height", y - top)
    outer = [0, 0, left + width + box["border_right"], top + height + box["border_bottom"]]
    # A colored item absent from the control must have exactly zero main
    # size in the test, not merely be outside the host's content area.
    result = [outer]
    x, y = left, top
    for key in keys:
        rect = frames.get(key, [x, y, width if vertical else 0, 0 if vertical else height])
        result.append(rect)
        x, y = (left, rect[1] + rect[3]) if vertical else (rect[0] + rect[2], top)
    # Only boxes actually in the reference have ink. Keep its own paint
    # order even when the test has an extra zero-sized flex item.
    layers = [(outer, visual), *((frame, (color, {})) for color, frame in frames.items())]
    return result, (visual, margins), layers


def collect(path, row, ref):
    try:
        test, target = local_pair(path, row, ref, read)
        if test.origin != target.origin:
            return []
        boxes, expected, identities = [], [], []
        shells, controls = [], []
        vertical = test.roots[0]["style"].get("flex-direction", "row") == "column"
        for host, control in zip(test.roots, target.roots, strict=True):
            box, visual, keys, axis = _subject(host)
            frames, check, layers = _control(control, keys, vertical)
            if axis != vertical or visual != check:
                raise ValueError("different control decoration")
            boxes.append(box)
            shells.append(visual[0])
            identities.append([(color, {}) for color in keys])
            expected.append(frames)
            controls.append(layers)
        return [dict(kind="reftest", name=path.name, reference=ref, comparison="sizing-border-boxes",
                     flow=flow(test, target, vertical), surface=dict(strips=True, shells=shells), strip_controls=controls,
                     boxes=boxes, expected=expected, identities=identities)]
    except (ValueError, KeyError, TypeError, IndexError):
        return []
