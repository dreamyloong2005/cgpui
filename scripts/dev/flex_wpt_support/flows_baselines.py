"""Compare ordered baseline groups with the independently stacked label control."""
from .geometry_text import text_fields
from . import line_runs_paint
from .position_style import dimensions, px


def _text(node, face, em):
    if node["children"] or not node.get("text") or " " in node["text"]:
        raise ValueError("expected isolated baseline word")
    return text_fields(dict(text=node["text"], default_family=face),
                       {"font-size": node["style"].get("font-size", f"{em}px")})


def _parts(doc):
    outer, = doc.roots
    stack, adjacent = outer["children"]
    s, t = outer["style"], stack["style"]
    if (s.keys() != {"display", "height", "align-items", "border"} or s["border"] != "1px solid black"
            or s["align-items"] not in ("baseline", "last baseline") or s["display"] != "flex"
            or t.keys() != {"display", "flex-wrap", "width"} or t["display"] != "flex"
            or t["flex-wrap"] not in ("wrap", "wrap-reverse") or adjacent["style"]):
        raise ValueError("unmodeled nested baseline group")
    return s, t, stack["children"], adjacent


def build(test, control, face, em):
    s, t, nodes, note = _parts(test)
    u, v, labels, ref = _parts(control)
    if s != u or t != v or note["text"] != ref["text"] or not nodes:
        raise ValueError("different baseline controls")
    root, _ = dimensions(s)
    nested, _ = dimensions(t, child=True)
    nested.update(flex=True, children=[])
    probes = []
    for node, label in zip(nodes, labels, strict=True):
        style, css = node["style"], label["style"]
        if (node.get("text") != label.get("text") or css.keys() != {"font-size", "background", "width"}
                or css["width"] != v["width"] or style.keys() != css.keys() | {"order", "align-self"}
                or any(style[k] != val for k, val in css.items()) or style["align-self"] != "baseline"):
            raise ValueError("expected full-width ordered labels matching the control")
        box, _ = dimensions({k: style[k] for k in ("width", "align-self", "order")}, child=True)
        box.update(_text(node, face, em))
        nested["children"].append(box)
    root.update(available_width=test.available, children=[nested, _text(note, face, em)])
    for node in [*labels, ref]:
        probes.append(dict(measure_text=True, measure_baseline=True, **_text(node, face, em)))
    plan = dict(available=control.available, width=px(v["width"]), height=px(u["height"]),
                reverse=v["flex-wrap"] == "wrap-reverse", last=u["align-items"] == "last baseline")
    return dict(boxes=[root, *probes], expected=plan, comparison="nested-label-baselines",
                **line_runs_paint.pair(test.roots[0], control.roots[0]))


def compare(case, results):
    actual, *measurements = results
    probes = []
    for group in measurements:
        (x, baseline, width, height), = group
        if x or not 0 < baseline <= height or width <= 0:
            raise ValueError("invalid standalone label baseline")
        probes.append((baseline, width, height))
    *rows, (b, w, h) = probes
    plan = case["expected"]
    W, H = plan["width"], plan["height"]
    stack = sum(q for _, _, q in rows)
    if stack > H or w + W > plan["available"] - 2:
        raise ValueError("unexpected control overflow")
    # Every full-width reference word starts a new line. A reversal puts
    # the last DOM child at the physical top, not at the first DOM position.
    y, cells, axes = 0, [], []
    for distance, _, extent in rows:
        top = stack - y - extent if plan["reverse"] else y
        cells.append([1, top, W, extent])
        axes.append(top + distance)
        y += extent
    axis = max(axes) if plan["last"] else min(axes)
    shared = H - max(stack - axis, h - b) if plan["last"] else max(axis, b)
    start = 1 + shared - axis
    target = [[0, 0, plan["available"], H + 2], [1, start, W, stack],
              *[[x, start + t, sw, sh] for x, t, sw, sh in cells], [W + 1, 1 + shared - b, w, h]]
    error = max(abs(a - b) for observed, goal in zip(actual, target, strict=True)
                for a, b in zip(observed, goal, strict=True))
    return dict(status="passed" if error <= .001 else "failed", actual=actual,
                control=target, probes=probes, max_difference=error)
