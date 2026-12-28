"""Anchor empty inline-flex boxes and single runs against inline-block controls."""
from .reference_alignment_source import EDGES, extent, geometry, run
from .reference_baseline_source import leaf


def build(test, control, body, face, em, probes):
    style, ref = test["style"], control["style"]
    if (style.get("display") != "inline-flex" or ref.get("display") != "inline-block"
            or ref.keys() - EDGES - {"display", "background"}
            or {k: v for k, v in style.items() if k not in ("display", "flex-direction")} !=
            {k: v for k, v in ref.items() if k != "display"}):
        raise ValueError("unmatched inline-block edges")
    host = dict(geometry(style), flex=True, children=[])
    if test.get("text") != control.get("text"):
        raise ValueError("unmatched run")
    if test.get("text"):
        fields = leaf(test, body, face, em)
        if fields != leaf(control, body, face, em):
            raise ValueError("unmatched run style")
        host["children"].append(dict(text_anonymous=True, **fields))
        probes.append(dict(measure_text=True, measure_baseline=True, **fields))
    for node, expected in zip(test["children"], control["children"], strict=True):
        if node != expected:
            raise ValueError("different out-of-flow or in-flow text")
        css = node["style"]
        if css.get("position") == "absolute":
            if css.keys() != {"position", "top", "font-size"} or css["top"] != "0":
                raise ValueError("unknown out-of-flow run")
            host["children"].append(dict(geometry(css), **run(node, face, em)))
        else:
            fields = leaf(node, body, face, em)
            host["children"].append(fields)
            probes.append(dict(measure_text=True, measure_baseline=True, **fields))
    return host, dict(css=ref, count=len(host["children"]), atomic=True)


def frames(plan, probes):
    box = geometry(plan["css"])
    left, top = extent(box, "left"), extent(box, "top")
    w = left + box["width"] + extent(box, "right")
    h = top + box["height"] + extent(box, "bottom")
    x = 1 + box["margin_left"]
    if plan["count"]:
        baseline, _, _ = next(probes)
        if not baseline:
            raise ValueError("invalid text baseline")
        base = top + baseline
    else:
        # An empty inline-block's baseline is the lower margin edge.
        base = h + box["margin_bottom"]
    y = 128 - base
    cells = [[0, 0, 784, 128 + max(.2, h + box["margin_bottom"] - base)],
             [0, 0, 1, 128], [x, y, w, h]]
    if plan["count"] == 2:
        # The abspos run is outside the reference's inline formatting context.
        cells.append([])
    if plan["count"]:
        cells.append([x + left, y + top])
    return cells
