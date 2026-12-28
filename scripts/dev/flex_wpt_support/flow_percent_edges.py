"""Independent border and fixed-position controls for cyclic inline percentages."""
import re
from .flow_scroll_boxes import fields, native
from .position_style import SIDES, px


def _padding(test, control):
    host, = test.roots
    target, = control.roots
    outer, empty = host["children"]
    shell, tail = target["children"]
    item, = outer["children"]
    inner, = shell["children"]
    border = shell["style"]["border"]
    if (host["style"] != target["style"] or empty != tail or empty["children"] or item["children"]
            or inner["children"] or item["style"]["display"] != "inline-flex"
            or outer["style"]["display"] != "inline-flex" or shell["style"]["display"] != "block"
            or inner["style"]["display"] != "block" or
            any(n["style"]["border"] != border for n in (outer, item, inner))):
        raise ValueError("unmatched trailing block or borders")
    # The trailing empty block has no ink. It follows the inline panel and
    # is left outside this isolated inline formatting context.
    style = dict(item["style"])
    pct = re.fullmatch(r"(\d+)%", style.pop("padding"))
    if not pct:
        raise ValueError("expected a cyclic percentage")
    child = fields(dict(item, style=style))
    child.update({"padding_percent_" + k: int(pct[1]) for k in SIDES})
    box = dict(fields(outer, root=True), available_width=px(host["style"]["width"]), children=[child])
    b = px(border.split()[0])
    w, h = px(shell["style"]["width"]), px(shell["style"]["height"])
    floor = 2*(b+px(inner["style"]["padding"]))
    frames = [[0, 0, w+2*b, h+2*b], [b, b, max(w, floor), floor]]
    return dict(comparison="scroll-fixed-controls", boxes=[box], scroll_gutters=[0], expected=[frames])


def _fixed(test, control):
    host, = test.roots
    target, = control.roots
    child, = host["children"]
    if (host["style"]["position"] != "fixed" or target["style"]["position"] != "fixed"
            or any(n["style"].keys() != {"position", "background"} for n in (host, target))
            or child["style"] != {"display": "flex", "flex-direction": "column"}):
        raise ValueError("unexpected positioned wrapper")
    # A fixed shrink-to-fit block with one in-flow stretch child and no
    # edges gives that child the same available size and content area.
    box = dict(native(child), available_width=test.available, shrink_to_fit=True, fixed=True)
    probes = []
    for panel, ref in zip(child["children"], target["children"], strict=True):
        label, = panel["children"]
        if (panel["style"] != {"display": "flex"} or label["children"] or ref["children"] or ref["style"]
                or label["text"] != ref["text"] or " " in ref["text"]
                or label["style"]["background"] != target["style"]["background"]):
            raise ValueError("different text or fixed background")
        probes.append(dict(fields(ref, root=True), measure_text=True))
    return dict(comparison="scroll-shrink-fixed", boxes=[box, *probes], expected=dict(limit=control.available))


def collect(test, control, name):
    build = _fixed if name == "position-fixed-001.html" else _padding
    return [dict(kind="flows", **build(test, control))]


def compare(case, results):
    frames, *probes = results
    w = max(probe[0][2] for probe in probes)
    if w > case["expected"]["limit"] or w <= 0:
        raise ValueError("fixed label does not fit")
    target, y = [], 0
    for (rect,) in probes:
        h = rect[3]
        if h <= 0 or rect[2] <= 0:
            raise ValueError("empty fixed label")
        target.extend([[0, y, w, h]] * 2)
        y += h
    target.insert(0, [0, 0, w, y])
    ok = all(abs(a-b) < .001 for r, t in zip(frames, target, strict=True) for a, b in zip(r, t, strict=True))
    return dict(status="passed" if ok else "failed", actual=frames, control=target)
