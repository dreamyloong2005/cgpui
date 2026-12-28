"""Compare nested percentage sizes with block controls and native scroll queries."""
from . import flow_percent_edges
from .flow_scroll_boxes import CLASSIC, metrics, native
from .position_style import px


def _auto(panel, ref, available, gutter):
    item, = panel["children"]
    other, = ref["children"]
    leaf, = other["children"]
    empty, = leaf["children"]
    s = ref["style"]
    if (any(panel["style"][k] != s[k] for k in ("overflow", "border", "padding")) or s["overflow"] != "scroll"
            or other["style"] or item["children"] != other["children"] or empty["style"] or empty["children"]):
        raise ValueError("different auto-height block contents")
    edge = px(s["padding"]) + px(s["border"].split()[0])
    w, h = available - 2*edge - gutter, px(leaf["style"]["height"])
    rect = [edge, edge, w, h]
    return [[0, 0, available, h+2*edge+gutter], rect, rect, [edge, edge, w, 0]]


def _definite(panel, ref, available, gutter):
    item, = panel["children"]
    inner, = item["children"]
    leaf, = ref["children"]
    s = ref["style"]
    forced = s.get("overflow") == "scroll"
    if (panel["style"]["margin-bottom"] != s["margin-bottom"] or leaf["style"]["height"] != "100%"
            or inner["style"] != leaf["style"] or inner["children"] or leaf["children"]
            or inner.get("text") or leaf.get("text") or forced != (item["style"].get("overflow") == "scroll")):
        raise ValueError("different nested percentage contents")
    h = px(s["height"])
    bar = gutter if forced else 0
    rect = [0, 0, available, h]
    return [rect, rect, [0, 0, available-bar, h-bar]]


def _horizontal(panel, ref, available, gutter):
    item, = panel["children"]
    other, = ref["children"]
    label, = other["children"]
    s = ref["style"]
    if (panel["style"]["background"] != s["background"] or s["display"] != "inline-block"
            or item["style"]["overflow-x"] != "scroll" or other["style"]["overflow-x"] != "scroll"
            or item["children"] != other["children"] or label["style"]["height"] != "100%"
            or other["style"]["height"] not in ("100%", s["height"])):
        raise ValueError("different stretched label or scrollbar")
    w, h = px(label["style"]["width"]), px(s["height"])
    rect = [0, 0, w, h]
    return [rect, rect, [0, 0, w, h-gutter]]


def _indefinite(panel, ref, available, gutter):
    item, = panel["children"]
    other, = ref["children"]
    pct, = item["children"]
    child, = other["children"]
    tall, = child["children"]
    s, t = item["style"], other["style"]
    if (ref["style"]["display"] != "inline-block" or any(s[k] != t[k] for k in ("background", "width", "overflow"))
            or t["width"] != ref["style"]["width"] or pct["children"] != child["children"]
            or child["style"] != {"background": pct["style"]["background"]} or tall["children"]):
        raise ValueError("different indefinite-height contents")
    w, h = px(t["width"]), px(t["height"])
    # Auto bars are overlay; classic forced gutters reduce the content box only.
    rect = [0, 0, w, h]
    inner = [0, 0, w - (gutter if t["overflow"] == "scroll" else 0), px(tall["style"]["height"])]
    return [rect, rect, inner, inner]


_BUILDERS = {"auto-height-column-with-border-and-padding.html": _auto, "flexbox-definite-sizes-005.html": _definite,
             "percentage-heights-004.html": _horizontal, "percentage-heights-015.html": _indefinite}
NAMES = _BUILDERS.keys() | {"percentage-padding-002.html", "position-fixed-001.html"}


def collect(test, control, name):
    if test.available != control.available:
        raise ValueError("different document widths")
    if name not in _BUILDERS:
        return flow_percent_edges.collect(test, control, name)
    build = _BUILDERS[name]
    boxes, expected, checks, gutters = [], [], [], []
    for gutter in (0, CLASSIC):
        for panel, ref in zip(test.roots, control.roots, strict=True):
            box = native(panel, gutter)
            box["available_width"] = test.available
            frames = build(panel, ref, control.available, gutter)
            target = 0 if build == _auto else 1
            heights = (frames[-1][3], frames[1][3]) if build == _indefinite else None
            check = metrics(box, target, heights=heights)
            if build == _horizontal:
                check["expected"].append(dict(target=0, axis=1, operation="size", value=frames[-1][3]))
            boxes.append(box)
            gutters.append(gutter)
            expected.append(frames)
            checks.append(check)
    return [dict(kind="flows", comparison="scroll-fixed-controls", boxes=boxes,
                 scroll_gutters=gutters, expected=expected), *checks]
