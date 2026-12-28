"""Paired left floats with transparent Ahem runs and an independent fixed control."""
import re

from . import boxes, diagram, pixels, protocol, reference
from .parsing_cases import case

PATH = re.compile(r"layout-algorithm/grid-percent-(?:cols|rows)-(?:filled|spanned)-shrinkwrap-001\.html")
_METRICS = {"selected", "font-size", "font-family", "line-height", "color"}
_COLORS = {k for k in reference.BORDER if k.endswith("-color")}
_PLACEMENT = {"grid-row-start", "grid-column-start"}
_AXES = {"grid-template-rows", "grid-template-columns"}
_MARGINS = {"margin-" + d for d in reference.SIDES}


def _text(nodes, styles, i, end):
    node, s = nodes[i], styles[i]
    text = node["text"].strip(reference.SPACE)
    if (node["tag"] != "div" or not re.fullmatch(r"[A-Z]{1,32}(?:\0[A-Z]{1,32}){0,15}", text)
            or s.keys() - _METRICS - _COLORS - _PLACEMENT - {"background-color"}
            or s.get("color") != "rgba(0, 0, 0, 0)" or s.get("font-size") != s.get("line-height")
            or text.count("\0") != end - i - 1):
        raise ValueError("expected transparent Ahem run")
    for j in range(i+1, end):
        n, t = nodes[j], styles[j]
        if (n["parent"] != i or n["tag"] != "br" or n["attrs"] or t.get("display") != "inline"
                or t.keys() - _METRICS - _COLORS - {"display"}
                or any(t.get(k) != s.get(k) for k in _METRICS)):
            raise ValueError("styled or misplaced Ahem hard break")
    b = boxes.dimensions(s) | boxes.text_run(text, s)
    diagram.put_color(b, "fill", reference.color(s.get("background-color", "")))
    if "fill_r" not in b or b["line_height"] <= 0:
        raise ValueError("empty Ahem item")
    return b


def _float(nodes, styles, i, end, fixed):
    s = styles[i]
    fields = _AXES | _METRICS | _MARGINS | reference.BORDER | {
        "display", "grid-auto-flow", "float", "justify-content", "align-content"}
    axes = s.keys() & _AXES
    if (nodes[i]["tag"] != "div" or nodes[i]["text"].strip(reference.SPACE)
            or s.get("display") != "grid" or s.get("float") != "left" or s.keys() - fields
            or len(axes) != 1 or s.get("grid-auto-flow", "row") !=
            ("column" if "grid-template-rows" in axes else "row")):
        raise ValueError("unexpected shrink-to-fit host")
    pattern = r"\d+px \d+px \d+px" if fixed else r"auto \d+% auto"
    if not re.fullmatch(pattern, s[next(iter(axes))]):
        raise ValueError("expected percentage test and fixed track controls")
    clean = {k: v for k, v in s.items() if k != "float" and k not in _MARGINS}
    b = boxes.dimensions(clean, True)
    diagram.decorate(nodes[i], clean, b, True)
    for d in reference.SIDES:
        m = reference.length(s.get("margin-"+d, "0px"))
        if m < 0 or not m.is_integer() or not b.get("border_"+d):
            raise ValueError("negative or fractional float margin or missing border")
        b["m"+d[0]] = m
    items = [j for j in range(i+1, end) if nodes[j]["parent"] == i]
    if len(items) != 3 or items[0] != i+1:
        raise ValueError("expected three shrink-to-fit items")
    b["children"] = [_text(nodes, styles, j, stop)
                     for j, stop in zip(items, [*items[1:], end], strict=True)]
    # CSS 2 §10.3.5 resolves a float's automatic width as fit-content.
    b["template"] = boxes.template(s) + ";inline-size:fit-content"
    return b


def _scene(nodes, styles, i, fixed):
    roots = [j for j in range(i, len(nodes)) if nodes[j]["parent"] == -1]
    if len(roots) != 2 or roots[0] != i:
        raise ValueError("expected two left floats")
    floats = [_float(nodes, styles, i, roots[1], fixed),
              _float(nodes, styles, roots[1], len(nodes), True)]
    return case(nodes[i]["line"], "reftest", property="shrink-floats",
                context=dict(available_width=784), children=floats)


def pair(nodes, styles, i, ref, css, j, path):
    result = _scene(nodes, styles, i, False)
    target = _scene(ref, css, j, True)
    if protocol.request(0, result) == protocol.request(0, target):
        raise ValueError("identical shrink-to-fit queries")
    result.update(reference=path, reference_case=target)
    return result


def _paint(query, rects):
    # Four solid strokes followed by the three visible item backgrounds.
    # Reject a missing control, even if absent from both native responses.
    if len(rects) != 14 or any(min(w, h) <= 0 or x < 0 or x+w > 784 or y < 0 or y+h > 500
                               for x, y, w, h, *_ in rects):
        raise ValueError("missing or clipped floated Grid")
    x = 0
    for box, group in zip(query["children"], [rects[:7], rects[7:]], strict=True):
        x += box["ml"]
        rgb = lambda b, name: [b[name+"_"+c] for c in "rgb"]
        colors = [rgb(box, "stroke")]*4 + [rgb(child, "fill") for child in box["children"]]
        if [r[4:] for r in group] != colors or group[0][:2] != [x, box["mt"]]:
            raise ValueError("missing float ink or advance")
        x += group[0][2] + box["mr"]
    return rects


def compare(query, value, references, paint):
    try:
        if len(references) != 1 or references[0][0] != "ok":
            raise ValueError("missing native shrinkwrap reference")
        actual = _paint(query, paint(value))
        target = _paint(query["reference_case"], paint(references[0][1]))
        return dict(pixels.compare(actual, target), actual=actual, expected_rectangles=target)
    except ValueError as error:
        return dict(status="failed", error=str(error))
