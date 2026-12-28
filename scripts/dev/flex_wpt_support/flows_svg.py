"""Compare complete icon and text geometry to explicit-width SVG controls."""
from copy import deepcopy
import re

from .geometry_boxes import native_box
from .geometry_text import text_fields
from .position_style import SIDES, px
from . import symbol_ink_source


def _icon(node, control):
    src, = node["children"]
    ref, = control["children"]
    s, t = node["style"], control["style"]
    expected = {"width": "100%", "height": "100%"}
    if src["tag"] == "svg":
        expected["fill"] = "green"
    if (src != ref or src["style"] != expected or src["children"] or "text" in src or
            s.keys() != {"display", "width", "height", "aspect-ratio"} or
            node["attrs"]["class"] != "box" or s["width"] != "auto" or
            s["display"] not in ("inline-flex", "block") or s["display"] != t["display"] or
            t.keys() - {"display", "height", "width"}):
        raise ValueError("different icon or unmodeled aspect-ratio box")
    style = dict(s)
    style["aspect-ratio"] = re.sub(r"\s*/\s*", " / ", style["aspect-ratio"])
    box = native_box(dict(text=""), style, {}, False)
    box["children"] = [native_box(dict(src, text=""), {"width": "100%", "height": "100%"}, s, False)]
    return box


def _row(node, control, font):
    s, t = node["style"], control["style"]
    if (s["border"] != "1px solid #888" or t["border"] != s["border"] or
            s.get("margin-bottom") != t.get("margin-bottom")):
        raise ValueError("different icon panel decorations")
    if node["attrs"]["class"] == "wrap":
        # A single atomic inline child is the entire intrinsic contribution.
        # Query it with zero available space for min-content, unlimited for max.
        icon, = node["children"]
        target, = control["children"]
        if (s["width"] not in ("min-content", "max-content") or t.keys() != s.keys() or
                s.keys() != {"width", "border", "margin-bottom"} or "width" in target["style"]):
            raise ValueError("unexpected intrinsic wrapper")
        box = _icon(icon, target)
        if s["width"] == "min-content":
            box["available_width"] = 0
        return box, dict(width=px(t["width"]), height=px(target["style"]["height"])), None
    group, label = node["children"]
    reference, note = control["children"]
    icon, = group["children"]
    target, = reference["children"]
    if (s != t or s.keys() - {"display", "border", "margin-bottom", "width", "justify-content"} or
            s["display"] != "flex" or s["justify-content"] != "center" or label != note or
            label["style"] or label["children"] or " " in note["text"] or
            group["style"] != reference["style"] or group["style"] != {"display": "inline-flex"}):
        raise ValueError("expected identical centered icon and adjacent label")
    run = text_fields(label, font)
    icons = dict(flex=True, style="display:inline-flex", children=[_icon(icon, target)])
    row = dict(width=px(s["width"]), style="display:flex;justify-content:center", children=[icons, run])
    row.update({"border_" + side: px(s["border"].split()[0]) for side in SIDES})
    plan = dict(panel=px(t["width"]), width=px(target["style"]["width"]), height=px(target["style"]["height"]))
    return row, plan, run


def build(test, target):
    if test.font != target.font or test.resource != target.resource or target.scripts:
        raise ValueError("mismatched symbol definition, font or script")
    boxes, expected, runs = [], [], []
    for node, control in zip(test.roots, target.roots, strict=True):
        box, plan, run = _row(node, control, test.font)
        boxes.append(box)
        expected.append(plan)
        if run:
            runs.append(run)
    if not runs or any(run != runs[0] for run in runs):
        raise ValueError("expected a common panel label")
    boxes.append(dict(runs[0], measure_text=True))
    data = dict(boxes=boxes, expected=expected, comparison="replaced-icon-viewports",
                surface=dict(replaced=symbol_ink_source.describe(test)),
                replaced_controls=symbol_ink_source.describe(target))
    if test.scripts:
        script, = test.scripts
        mutation = re.fullmatch(r'\s*document\.body\.offsetTop;\s*document\.querySelector\("#dyn \.box"\)'
                                r'\.style\.height\s*=\s*"(\d+px)";\s*', script)
        if not mutation:
            raise ValueError("unmodeled SVG mutation")
        index, = [i for i, node in enumerate(test.roots) if node["attrs"].get("id") == "dyn"]
        data["before"] = deepcopy(boxes)
        boxes[index]["children"][0]["children"][0]["height"] = px(mutation[1])
    return data


def compare(case, results):
    *panels, probe = results
    (x, y, text, line), = probe
    if x or y or text <= 0 or line <= 0:
        raise ValueError("invalid icon label metrics")
    controls = []
    for plan in case["expected"]:
        w, h = plan["width"], plan["height"]
        if "panel" not in plan:
            controls.append([[0, 0, w, h], [0, 0, w, h]])
            continue
        width, height = plan["panel"], max(line, h)
        if width < text + w:
            raise ValueError("unexpected reference overflow")
        left = 1 + (width - text - w) / 2
        controls.append([[0, 0, width + 2, height + 2], [left, 1, w, height],
                         [left, 1, w, h], [left, 1, w, h], [left + w, 1, text, height]])
    mismatches = [i for i, (actual, target) in enumerate(zip(panels, controls, strict=True))
                  if any(abs(a - b) > .001 for rect, goal in zip(actual, target, strict=True)
                         for a, b in zip(rect, goal, strict=True))]
    return dict(status="failed" if mismatches else "passed", actual=panels, control=controls, probe=probe,
                mismatched_panels=mismatches)
