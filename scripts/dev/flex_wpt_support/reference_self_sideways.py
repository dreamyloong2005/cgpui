"""Sideways-rl first and last baselines versus explicit start/end wrappers."""
from .position_style import px
from .reference_alignment_source import geometry, run


def build(test, control, family, em):
    boxes, probes, plans = [], [], []
    for root, ref in zip(test.roots, control.roots, strict=True):
        css = root["style"]
        if (css != ref["style"] or css.get("float") != "left" or css.get("display") != "flex" or
                css.get("writing-mode") != "sideways-rl" or css.get("border") != "1px dashed blue" or
                css.keys() - {"display", "width", "float", "writing-mode", "border", "font", "flex-flow"}):
            raise ValueError("unsupported sideways wrapper")
        host = geometry(css, False)
        host["children"] = []
        sources = iter(root["children"])
        groups = []
        for wrapper in ref["children"]:
            style = wrapper["style"]
            if style["align-self"] not in ("start", "end") or style.keys() - {
                    "writing-mode", "font", "margin-left", "margin-right", "align-self", "background"}:
                raise ValueError("unexpected sideways reference")
            nodes = wrapper["children"] or [wrapper]
            for label in nodes:
                actual = next(sources, None)
                if actual is None:
                    raise ValueError("missing label")
                fields = run(actual, family, em)
                if (actual.get("text") != label["text"] or fields != run(label, family, em) or
                        actual["style"]["background"] != label["style"]["background"] or
                        label != wrapper and label["style"]["display"] != "inline-block"):
                    raise ValueError("different label or typography")
                host["children"].append(dict(geometry(actual["style"]), **fields))
                probes.append(dict(measure_text=True, **fields))
            groups.append(dict(start=style["align-self"] == "start", size=len(nodes),
                               right=px(style["margin-right"]), left=px(style["margin-left"])))
        if next(sources, None) is not None:
            raise ValueError("extra label")
        boxes.append(host)
        plans.append(dict(width=px(ref["style"]["width"]), groups=groups))
    return dict(boxes=boxes + probes, expected=plans, sideways=True)


def frames(plan, probes):
    width = plan["width"]
    y, cells = 1, []
    for group in plan["groups"]:
        sizes = [next(probes) for _ in range(group["size"])]
        # The adjacent inline-blocks have identical fonts and align their last
        # lines, i.e. they share the physical left edge in sideways-rl.
        x = width - group["right"] - max(w for _, w, _ in sizes) if group["start"] else group["left"]
        for _, w, h in sizes:
            cells.append([x + 1, y, w, h])
            y += h
    return [[0, 0, width + 2, y + 1], *cells]
