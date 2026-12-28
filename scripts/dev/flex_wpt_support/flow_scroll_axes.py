"""Compare green strips, gutters, and borders against separate block/inline controls."""
from .flow_scroll_boxes import CLASSIC, metrics, native
from . import scroll_cross_ink
from .position_style import px


def _control(control):
    s = control["style"]
    vertical = s.get("writing-mode") == "vertical-lr"
    axis = "width" if vertical else "height"
    length = 0
    cross = px(s["height"]) if vertical else None
    found = []
    for part in control["children"]:
        css = part["style"]
        if part["children"] or css["background-color"] != "green":
            raise ValueError("unexpected control stripe")
        if not vertical:
            if cross is not None and px(css["width"]) != cross:
                raise ValueError("different stripe widths")
            cross = px(css["width"])
        if (bar := css.get("overflow-y" if vertical else "overflow-x")):
            if bar != "scroll":
                raise ValueError("unexpected scrollbar")
            found.append(True)
        length += px(css.get(axis, f"{CLASSIC}px" if bar else "0"))
    if len(found) != 1:
        raise ValueError("expected one classic scrollbar")
    return [length, cross] if vertical else [cross, length]


def collect(test, ref, name):
    if (test.pseudo != {"content": '""', "position": "absolute", "inset": "0",
                        "background-color": "red", "z-index": "-1"} or test.scripts):
        raise ValueError("unexpected scroll underlay")
    source, = test.roots
    target, = ref.roots
    boxes, expected, checks = [], [], []
    subjects, controls = [], []
    for wrap, control in zip(source["children"], target["children"], strict=True):
        panel, = wrap["children"]
        css = panel["style"]
        y = css.get("overflow-y") == "scroll"
        border = css["border-right" if y else "border-bottom"]
        if (css["background-color"] != "green" or not border.endswith(" solid green")
                or any(c["style"]["background-color"] != "green" for c in panel["children"])
                or y != (control["style"].get("writing-mode") == "vertical-lr") or
                any(wrap["style"][k] != control["style"][k] for k in ("top", "left", "position"))):
            raise ValueError("different positioned scroll strips")
        box = native(panel, CLASSIC)
        axis = "height" if css.get("writing-mode") == "vertical-lr" else "width"
        if axis in wrap["style"]:
            box["available_" + axis] = px(wrap["style"][axis])
        boxes.append(box)
        subjects.append(scroll_cross_ink.brushes(panel, test.pseudo))
        controls.append(scroll_cross_ink.stripes(control))
        expected.append(_control(control))
        checks.append(metrics(box, 0))
    return [dict(kind="flows", comparison="scroll-strips", boxes=boxes, expected=expected,
                 surface=dict(scroll_fixed=subjects), scroll_fixed_controls=controls), *checks]


def compare(case, results):
    # The aligned children must fully cover the red ::before in the client area.
    from .reference_pixels import raster
    ok = bool(results)
    for box, frames, size in zip(case["boxes"], results, case["expected"], strict=True):
        w, h = size
        dx = box.get("gutter_x", 0) + box.get("border_right", 0)
        dy = box.get("gutter_y", 0) + box.get("border_bottom", 0)
        if frames[0] != [0, 0, w, h]:
            ok = False
            continue
        area = [[0, 0, w - dx, h - dy, 0x008000]]
        painted = [[*r, 0x008000] for r in frames[1:]]
        if raster(area) != raster(painted):
            ok = False
    return dict(status="passed" if ok else "failed", actual=results)
