"""Nested stretched flex item versus a simple fixed-width, single-line control."""
from .position_style import px
from .reference_alignment_source import geometry, run


def build(test, control, family, em):
    wrapper, = test.roots
    ref, = control.roots
    column, = wrapper["children"]
    item, = column["children"]
    row, = item["children"]
    first, second = row["children"]
    parent, css = wrapper["style"], ref["style"]
    size = {"font-size": css["font-size"]}
    if (parent.keys() != {"width", "font-size"} or css != {**parent, "background": "lime"} or
            column["style"] != {**size, "display": "flex", "flex-direction": "column"} or
            item["style"] != {**size, "background": "red"} or row["style"] != {**size, "display": "flex"} or
            first["style"] != {**size, "flex": "1", "background": "lime"} or first["style"] != second["style"] or
            second["children"] or second.get("text") or first["text"] != ref["text"]):
        raise ValueError("unexpected nested stretch layout")
    fields = run(first, family, em)
    if fields != run(ref, family, em):
        raise ValueError("reference text differs")
    leaves = [dict(geometry(first["style"]), **fields), geometry(second["style"])]
    inner = dict(geometry(row["style"]), flex=True, children=leaves)
    child = dict(geometry(item["style"]), children=[inner])
    # The sole unstyled wrapper establishes a definite available width.
    root = dict(geometry(column["style"], False), available_width=px(parent["width"]), children=[child])
    probe = dict(measure_text=True, **fields)
    return dict(boxes=[root, probe], expected=[dict(stretch=px(css["width"]))], stretch=True)


def frames(plan, probes):
    width = plan["stretch"]
    _, natural, h = next(probes)
    if natural > width / 2:
        raise ValueError("control run would wrap")
    return [[0, 0, width, h] for _ in range(3)] + [[0, 0, width / 2, h], [width / 2, 0, width / 2, h]]
