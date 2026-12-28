"""Compare source Flex items against their independent float or block controls."""
import re

from . import reference_self_columns as columns, reference_self_groups as groups
from . import reference_self_lines, reference_self_offsets
from . import reference_self_sideways as sideways, reference_self_stretch as stretch
from . import reference_self_rows as horizontal
from .position_style import px
from .reference_alignment_source import EDGES, FONT, geometry, metrics, pair, run
from .reference_labels import defaults
from .self_ink_plan import attach

TARGET = re.compile(r"flexbox-align-self-(?:(?:vert-(?:rtl-)?00[1-5]|baseline-horiz-00(?:[2-8]|1[ab])|"
                    r"horiz-00(?:1-(?:block|table)|[2-5]))\.xhtml|stretch-vert-001\.html)")


def _panel(test, control, family, em, probes):
    css, host = test["style"], control["style"]
    row = css.get("display") == "inline-flex" or host.get("display") == "flex"
    if row and not horizontal.compatible(css, host):
        raise ValueError("unmodeled reference row")
    if not row and (css.get("display") != "flex" or host.keys() - EDGES - FONT - {"float", "direction", "clear"}
            or {k: v for k, v in css.items() if k not in {"display", "align-items", "align-self",
                                                        "flex-direction", "flex-wrap"}} !=
            {k: v for k, v in host.items() if k != "clear"}):
        raise ValueError("unknown panel container")
    column = css.get("flex-direction") == "column"
    box = geometry(css, False)
    box.update(available_width=784, children=[])
    rows = []
    flatten = horizontal.flatten if row else columns.flatten
    table = all(n["style"].get("display") == "table" for n in test["children"])
    for node, (label, mode, wrapper) in zip(test["children"], flatten(control), strict=True):
        style, ref = node["style"].copy(), label["style"]
        if (node.get("text") != label.get("text") or style.get("background") != ref.get("background")
                or style.keys() - EDGES - FONT - {"direction", "background", "align-self", "flex",
                                                   "display", "writing-mode"}):
            raise ValueError("unmatched label")
        if style.get("align-self") == "inherit":
            style["align-self"] = css.get("align-self", "auto")
        if style.get("align-self") == "initial":
            style["align-self"] = "auto"
        fields = run(node, family, em)
        if fields != run(label, family, em):
            raise ValueError("unmatched reference text style")
        child = geometry(style)
        if table:
            child.update(table_role=1, children=[dict(table_role=2, children=[fields])])
        elif "display" in style:
            raise ValueError("mixed formatting contexts")
        else:
            child.update(fields)
        box["children"].append(child)
        if column or row:
            probe = dict(measure_text=True, measure_baseline=not fields.get("vertical", False), **fields)
            if column and "width" in ref and ref["width"] != "100%":
                probe["available_width"] = px(ref["width"])
            probes.append(probe)
        rows.append((ref, mode, wrapper))
    if not rows:
        raise ValueError("empty reference")
    return box, dict(host=host, column=column, horizontal=row, table=table, rows=rows)


def collect(path, row, ref, browser):
    try:
        family, em = defaults(browser)
        if "baseline-horiz-001" in path.name:
            return reference_self_lines.build(path, row, ref, family, em)
        test, control, fuzzy = pair(path, row, ref, em)
        case = dict(kind="reftest", name=path.name, comparison="self-alignment-border-boxes", reference=ref)
        if re.search(r"baseline-horiz-00[4-8]|stretch-vert", path.name):
            adapter = stretch if "stretch" in path.name else sideways if "008" in path.name else groups
            return attach(dict(case, **adapter.build(test, control, family, em)), test, control)
        boxes, plans, probes = [], [], []
        for a, b in zip(test.roots, control.roots, strict=True):
            box, plan = _panel(a, b, family, em, probes)
            boxes.append(box)
            plans.append(plan)
        return attach(dict(case, boxes=boxes + probes, expected=plans, pixel_metadata=fuzzy), test, control)
    except (ValueError, KeyError, IndexError, TypeError):
        return []


def _block(plan):
    host = plan["host"]
    (css, mode, wrapper), = plan["rows"]
    if (mode != "block" or wrapper or host["border"] != "1px solid gray" or css["border"] != "1px solid black"
            or css.keys() - {"background", "height", "margin-top", "border"}):
        raise ValueError("unexpected fallback control")
    width = px(host["width"])
    return [[0, 0, width + 2, px(host["height"]) + 2], [1, 1 + px(css.get("margin-top", "0")),
                                                       width, px(css["height"]) + 2]]


def compare(case, results):
    n = 1 if case.get("stacked") else len(case["expected"])
    actual, probes = results[:n], list(metrics(results[n:]))
    it = iter(probes)
    if case.get("inline_offsets"):
        goal = [reference_self_offsets.frames(plan, it) for plan in case["expected"]]
    elif "stacked" in case:
        goal = groups.frames(case, it)
    elif "sideways" in case or "stretch" in case:
        goal = [(sideways if "sideways" in case else stretch).frames(plan, it) for plan in case["expected"]]
    else:
        goal = [columns.frames(plan, it) if plan["column"] else horizontal.frames(plan, it)
                if plan["horizontal"] else _block(plan) for plan in case["expected"]]
    if next(it, None) is not None:
        raise ValueError("unexpected label measurements")
    error = max(abs(v - w) for a, b in zip(actual, goal, strict=True)
                for r, s in zip(a, b, strict=True) for v, w in zip(r, s, strict=True))
    return dict(status="passed" if error <= .001 else "failed", control=goal,
                actual=actual, max_difference=error, probes=probes)
