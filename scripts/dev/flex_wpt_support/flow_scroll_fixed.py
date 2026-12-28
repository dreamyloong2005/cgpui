"""Independent physical border-box controls for fixed scroll shells."""
import re
from .flow_scroll_boxes import CLASSIC, metrics, native
from .position_style import edges, px


def _extent(style, axis, size):
    match = re.fullmatch(r"calc\(100% - (\d+px)\)", style[axis])
    if not match or style["box-sizing"] != "border-box":
        raise ValueError("expected a border-box percentage subtraction")
    return size - px(match[1])


def _subitem(panel, control):
    test, ref = panel["style"], control["style"]
    if (test["display"] != "inline-flex" or ref["display"] != "inline-block"
            or dict(test, display="inline-block") != ref or ref["vertical-align"] != "top"):
        raise ValueError("different inline panel hosts")
    _, edge, _ = ref["border"].split()
    b, w, h = px(edge), px(ref["width"]), px(ref["height"])
    outer, = panel["children"]
    item, = control["children"]
    sub, = item["children"]
    label, = outer["children"]
    s = item["style"]
    if (sub["style"] != label["style"] or sub["children"] or label["children"]
            or sub["style"]["height"] != "100%" or sub["style"]["width"] != "100%"
            or s["overflow"] != "scroll" or {k: v for k, v in s.items() if k not in ("width", "height", "box-sizing")}
            != {k: v for k, v in outer["style"].items() if k != "flex"}):
        raise ValueError("different positioned scroll contents")
    width, height = _extent(s, "width", w), _extent(s, "height", h)
    m, p = edges(s, "margin"), edges(s, "padding")
    border = edges({"border": s["border-width"]}, "border")
    x, y = b + m["margin_left"], b + m["margin_top"]
    dx, dy = border["border_left"] + p["padding_left"], border["border_top"] + p["padding_top"]
    leaf = [x + dx, y + dy, width - dx - border["border_right"] - p["padding_right"] - CLASSIC,
            height - dy - border["border_bottom"] - p["padding_bottom"] - CLASSIC]
    return [[0, 0, w + 2*b, h + 2*b], [x, y, width, height], leaf]


def _cross(panel, control):
    ref = control["style"]
    w, h = px(ref["width"]), px(ref["height"])
    frames = [[0, 0, w, h]]
    x = y = 0
    for child, item in zip(panel["children"], control["children"], strict=True):
        s = item["style"]
        if (child["children"] or item["children"] or s["overflow"] != "scroll" or
                child["style"]["overflow"] != "scroll" or s["background"] != child["style"]["background"]):
            raise ValueError("unexpected cross-line scroll item")
        a, b = px(s["width"]), px(s["height"])
        frames.append([x, y, a, b])
        if s.get("display") == "inline-block" and b == h:
            x += a
        elif "display" not in s and a == w:
            y += b
        else:
            raise ValueError("unexpected cross-line reference")
    if (x, y) not in ((w, 0), (0, h)):
        raise ValueError("reference does not cover the backing")
    return frames


def _maximum(panel, control):
    item, = control["children"]
    leaf, = item["children"]
    source, = panel["children"]
    if (source["children"][0]["style"] != leaf["style"] or source["style"]["overflow"] != "scroll"
            or item["style"]["overflow"] != "scroll" or source["style"]["background"] != item["style"]["background"]):
        raise ValueError("different max-height scroll contents")
    width = px(control["style"]["width"])
    w, h = px(leaf["style"]["width"]), px(leaf["style"]["height"])
    return [[0, 0, width, h], [0, 0, width, h], [0, 0, w, h]]


def collect(test, ref, name):
    fn = _subitem if name.startswith("percentage-") else _maximum if name.startswith("item-") else _cross
    boxes, expected, checks = [], [], []
    gutter = 0 if fn == _maximum else CLASSIC
    for panel, control in zip(test.roots, ref.roots, strict=True):
        box = native(panel, gutter)
        boxes.append(box)
        expected.append(fn(panel, control))
        checks.extend(metrics(box, i + 1) for i in range(len(panel["children"])))
    return [dict(kind="flows", comparison="scroll-fixed-controls", boxes=boxes,
                 scroll_gutters=[gutter]*len(boxes), expected=expected), *checks]
