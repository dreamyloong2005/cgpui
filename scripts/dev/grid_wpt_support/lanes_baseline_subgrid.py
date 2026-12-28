"""Preserve nested shared-axis Grids in baseline comparisons against ordinary Grid."""
from . import boxes, lanes_baseline_lines as lines, reference

PREFIX = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/baseline/"
MARGINS = {"margin-"+side for side in reference.SIDES}


def _leaf(node, style, parent, under):
    s = dict(style)
    rtl = s.get("direction") == "rtl"
    if rtl:
        if parent.get("direction") != "rtl" or node["text"] != "X" or s.get("font-family") != "Ahem":
            raise ValueError("unexpected RTL baseline run")
        del s["direction"]
    # LaneLine expects content dimensions with border and padding
    # represented separately. Convert a definite border-box width once.
    if "box-sizing" in s:
        if s.pop("box-sizing") != "border-box" or "width" not in s or "height" in s:
            raise ValueError("unsupported baseline border-box")
        w = boxes.dimensions(style)["width"]
        if w <= 0:
            raise ValueError("empty border-box content")
        s["width"] = f"{w}px"
    b = lines.line(node, s, parent, under)
    if rtl:
        b.update(rtl_word=True, declarations=b["declarations"]+";direction:rtl")
    return b


def tree(nodes, styles, start, end, under, lanes):
    root = styles[start]
    if (end-start > 22 or root.get("display") not in (
            ("grid-lanes", "inline-grid-lanes") if lanes else ("grid", "inline-grid")) or
            root.keys() - lines.GRID - lines.VISUAL - {"margin-left"} or
            boxes.px(root.get("margin-left", "0px")) < 0):
        raise ValueError("unexpected subgrid baseline root")
    children = {i: [] for i in range(start, end)}
    for i in range(start, end):
        n = nodes[i]
        if n["tag"] != "div" or "image" in n or (i != start and not start <= n["parent"] < i):
            raise ValueError("invalid baseline subgrid ancestry")
        if i != start:
            children[n["parent"]].append(i)

    def visit(i, ancestor_under, depth):
        node, s = nodes[i], styles[i]
        if depth > 4:
            raise ValueError("excessive baseline subgrid depth")
        if i != start and not children[i]:
            return _leaf(node, s, styles[node["parent"]], ancestor_under)
        if (not children[i] or node["text"].strip(reference.SPACE) or
                s.keys() - lines.GRID - lines.VISUAL - MARGINS - boxes.ITEM):
            raise ValueError("unexpected baseline subgrid content")
        # GridElement accounts for borders itself; unlike text boxes they
        # are not added to the padding fields on a nested Grid.
        out = lines.rect(s)
        if i != start:
            if (s.get("display") != "grid" or
                    sum(s.get("grid-template-"+a) == "subgrid" for a in ("columns", "rows")) != 1):
                raise ValueError("expected an ordinary single-axis subgrid")
            out["declarations"] = boxes.declarations(s, boxes.ITEM | {"direction", "writing-mode"})
            for side in reference.SIDES:
                if "margin-"+side in s:
                    out["margin_"+side] = boxes.px(s["margin-"+side])
        elif start == 0 and s["display"] in ("grid", "grid-lanes"):
            out.update(boxes.root_box(s, {"width": "800px"}))
        propagate = ancestor_under or s.get("text-decoration-line") == "underline"
        return out | dict(template=boxes.declarations(s, lines.GRID),
                          children=[visit(k, propagate, depth+1) for k in children[i]])

    return visit(start, under, 0) | dict(baseline_tree=True)
