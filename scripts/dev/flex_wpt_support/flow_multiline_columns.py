"""Four self-contained floats, separated by identical clearing paragraphs."""
from . import floats_ink_control
from .flow_multiline_source import COLORS, source_box
from .position_style import px
from .reference_pixels import compare_ink


def _panels(doc):
    if len(doc.roots) % 2:
        raise ValueError("missing clearing paragraphs")
    for node, paragraph in zip(doc.roots[::2], doc.roots[1::2], strict=True):
        if paragraph["tag"] != "p" or paragraph["style"]["clear"] != "left" or paragraph["children"]:
            raise ValueError("unexpected float clear")
        width = doc.available
        if node["style"].keys() == {"width"}:
            width = px(node["style"]["width"])
            node, = node["children"]
        yield node, width, (paragraph["style"], " ".join(paragraph["text"].split()))


def _stack(items, x):
    ink, y = [], 0
    for n in items:
        s = n["style"]
        if n["tag"] != "div" or n["children"] or "text" in n or s.keys() - {"width", "height", "background-color"}:
            raise ValueError("expected fixed-size block in float control")
        w, h = px(s["width"]), px(s["height"])
        ink.append([x, y, w, h, COLORS.get(s.get("background-color", "transparent"))])
        if "background-color" in s and ink[-1][-1] is None:
            raise ValueError("unknown column color")
        y += h
    return y, ink


def _reference(node):
    s = node["style"]
    if s["float"] != "left" or s.keys() != {"width", "height", "float", "background-color"}:
        raise ValueError("expected a fixed floating reference")
    background = [0, 0, px(s["width"]), px(s["height"]), COLORS[s["background-color"]]]
    children = node["children"]
    if children[0]["tag"] != "table":
        return [background, *_stack(children, 0)[1]]
    # HTML inserts one row for adjacent td tags. The solid table
    # background extends under transparent blocks, even outside the float.
    table, = children
    css = table["style"]
    if css != {"border-collapse": "collapse", "border-spacing": "0", "background-color": css["background-color"]}:
        raise ValueError("unsupported control table")
    x, height, ink = 0, None, []
    for cell in table["children"]:
        c = cell["style"]
        if cell["tag"] != "td" or c != {"padding": "0", "width": c["width"]} or cell["span"] != 1:
            raise ValueError("unexpected column control cell")
        h, frames = _stack(cell["children"], x)
        width = max(px(c["width"]), *(r[2] for r in frames))
        if height is not None and height != h:
            raise ValueError("unequal control column heights")
        x, height = x+width, h
        ink.extend(r for r in frames if r[-1] is not None)
    return [background, [0, 0, x, height, COLORS[css["background-color"]]], *ink]


def build(test, control):
    boxes, colors, expected = [], [], []
    for (node, w, p), (ref, limit, text) in zip(_panels(test), _panels(control), strict=True):
        if w != limit or p != text:
            raise ValueError("different float wrapper or clearing text")
        box, ink = source_box(node, w, None, True)
        boxes.append(box)
        colors.append([rgb for rgb, _ in ink])
        expected.append(_reference(ref))
    return dict(boxes=boxes, colors=colors, expected=expected, comparison="multiline-float-rgb",
                **floats_ink_control.columns(colors, expected))


def compare(case, results):
    panels = []
    for frames, colors, target in zip(results, case["colors"], case["expected"], strict=True):
        ink = [r+[rgb] for r, rgb in zip(frames, colors, strict=True)]
        # Match visible ink, including the part beyond the float. Its
        # height also controls the next clearing paragraph's origin.
        verdict = compare_ink(dict(expected=target), ink)
        if frames[0][3] != target[0][3]:
            verdict.update(status="failed", reason="different clearance")
        panels.append(verdict)
    ok = panels and all(p["status"] == "passed" for p in panels)
    return dict(status="passed" if ok else "failed", actual=panels)
