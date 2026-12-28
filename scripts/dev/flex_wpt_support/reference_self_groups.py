"""Multi-row baseline groups and references with explicit opposing offsets."""
from .position_style import px
from .reference_alignment_source import EDGES, FONT, extent, geometry, run
from .reference_baseline_flow import row_geometry


def build(test, control, family, em):
    boxes, groups, probes = [], [], []
    for root in test.roots:
        css = root["style"]
        if css.get("display") != "flex" or css.keys() - FONT - EDGES - {"display", "align-items", "flex-wrap"}:
            raise ValueError("unexpected grouped flex host")
        children = []
        for node in root["children"]:
            s = node["style"]
            if s.keys() - FONT - EDGES - {"background", "align-self", "writing-mode"}:
                raise ValueError("unexpected grouped label")
            children.append(dict(geometry(s), **run(node, family, em)))
        boxes.append(dict(geometry(css, False), available_width=test.available, children=children))
    stacked = len(test.roots) == 1 and len(control.roots) > 1
    if not stacked and len(test.roots) != len(control.roots):
        raise ValueError("mismatched group panels")
    for index, ref in enumerate(control.roots):
        actual = test.roots[0 if stacked else index]["children"]
        by_name = {n["text"]: (i, n) for i, n in enumerate(actual)}
        if len(by_name) != len(actual):
            raise ValueError("ambiguous panel text")
        items, css, refs = [], ref["style"], ref["children"]
        wrapper = None
        if len(refs) == 1 and refs[0]["children"]:
            wrapper = refs[0]["style"]
            refs = refs[0]["children"]
        for node in refs:
            i, source = by_name[node["text"]]
            style, fields = node["style"], run(node, family, em)
            if (source["style"].get("background") != style.get("background") or run(source, family, em) != fields
                    or style.keys() - EDGES - FONT - {"background", "align-self", "display", "writing-mode"}):
                raise ValueError("different reference label")
            probes.append(dict(measure_text=True, measure_baseline="vertical" not in fields, **fields))
            items.append((i, style, 1 + node["text"].count("\0")))
        groups.append(dict(host=css, rows=items, wrapper=wrapper))
    return dict(boxes=boxes + probes, expected=groups, stacked=stacked, available=control.available)


def _single(group, probes, width):
    css, wrapper = group["host"], group["wrapper"]
    root = geometry(css, False)
    h = root["height"]
    y, x = extent(root, "top"), extent(root, "left")
    cells = {}
    for i, style, lines in group["rows"]:
        box = geometry(style)
        baseline, w, height = next(probes)
        if "writing-mode" in style:
            if style["writing-mode"] != "vertical-rl":
                raise ValueError("unsupported orthogonal control")
            w, height = box["width"], box["height"]
            baseline = height
        elif style.get("display") == "inline-block":
            # An inline-block exports its last line; an inline-flex its first.
            if not baseline:
                raise ValueError("missing label baseline")
            baseline += height / lines * (lines - 1)
        if "align-self" in style:
            if style["align-self"] not in ("flex-start", "flex-end"):
                raise ValueError("unexpected alignment control")
            top = box["margin_top"] if style["align-self"] == "flex-start" else h - height - box["margin_bottom"]
        else:
            top = -baseline
        cells[i] = [x, y + top, w, height]
        x += w
    if wrapper or css.get("display") != "flex":
        shift = (h + y - px(wrapper["margin-bottom"]) - max(t + size for _, t, _, size in cells.values())
                 if wrapper else y - min(r[1] for r in cells.values()))
        for cell in cells.values():
            cell[1] += shift
    return [[0, 0, width, h + y + extent(root, "bottom")], *[cells[i] for i in range(len(cells))]]


def frames(case, probes):
    if not case["stacked"]:
        return [_single(group, probes, case["available"]) for group in case["expected"]]
    y = 0
    cells = {}
    for group in case["expected"]:
        w, height, _, row = row_geometry([(i, s) for i, s, _ in group["rows"]], group["host"], probes)
        for i, rect in row.items():
            if i in cells:
                raise ValueError("duplicate label")
            rect[1] += y
            cells[i] = rect
        y += height
    return [[[0, 0, w, y], *[cells[i] for i in range(len(cells))]]]
