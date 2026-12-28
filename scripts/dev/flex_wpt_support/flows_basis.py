"""Indefinite column sizing followed by a stretch pass with definite percentages."""
from .geometry_text import text_fields
from .position_style import dimensions, px
from .sizing_ink_style import describe


def _column(doc):
    row, = doc.roots
    col, = row["children"]
    if (row["style"] != {"display": "flex"} or col["style"] != {
            "display": "flex", "flex-direction": "column", "-webkit-flex-direction": "column"} or
            len(col["children"]) < 2):
        raise ValueError("expected an auto-height stretched column")
    return col


def build(test, target, face, em):
    col, reference = _column(test), _column(target)
    boxes, probes, borders = [], [], []
    for item, control in zip(col["children"], reference["children"], strict=True):
        node, = item["children"]
        label, = control["children"]
        css = item["style"]
        if (css.keys() != {"border", "flex"} or css["flex"] != "1 0 100%" or
                control["style"] != {"height": "100%", "flex": "1 0 auto", "border": css["border"]} or
                node["tag"] != "div" or label["tag"] != "div" or node.get("text") != label["text"] or
                node["children"] or label["children"] or label["style"] or node["style"] or " " in label["text"]):
            raise ValueError("unmodeled percentage-height reference")
        box, _ = dimensions(css, child=True)
        run = text_fields(dict(text=node["text"], default_family=face), {"font-size": f"{em}px"})
        boxes.append(dict(box, children=[run]))
        probes.append(dict(run, measure_text=True))
        borders.append(px(control["style"]["border"].split()[0]))
    column = dict(flex=True, style="flex-direction:" + col["style"]["flex-direction"], children=boxes)
    root = dict(available_width=test.available, children=[column])
    return dict(boxes=[root, *probes], expected=dict(width=target.available, borders=borders),
                comparison="stretched-column-basis", surface=dict(sizing=describe(test.roots)),
                sizing_controls=describe(target.roots))


def compare(case, results):
    actual, *readings = results
    sizes = []
    for group, edge in zip(readings, case["expected"]["borders"], strict=True):
        (x, y, w, h), = group
        if x or y or w <= 0 or h <= 0:
            raise ValueError("invalid unwrapped word")
        sizes.append((w, h, edge))
    # A percentage height behaves as auto while contributing to the outer
    # line. The final stretched column height is definite for its children.
    width = max(w + 2 * edge for w, _, edge in sizes)
    height = sum(h + 2 * edge for _, h, edge in sizes)
    target = [[0, 0, case["expected"]["width"], height], [0, 0, width, height]]
    top = 0
    for w, h, edge in sizes:
        # The unstyled inner div supplies a native text run, not another
        # painted block. Its ink starts at the border's inner edge.
        target.extend([[0, top, width, height + 2 * edge], [edge, top + edge, w, h]])
        top += height + 2 * edge
    error = max(abs(a - b) for rect, goal in zip(actual, target, strict=True)
                for a, b in zip(rect, goal, strict=True))
    return dict(status="passed" if error <= .001 else "failed", actual=actual, control=target,
                probes=readings, max_difference=error)
