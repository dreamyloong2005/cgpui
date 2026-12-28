"""Subgrid eligibility panels with a fixed independent inline-block reference."""
import re

from . import boxes, reference
from .parsing_cases import case

FLOW = {"font-size", "font-family", "line-height", "selected", "vertical-align"}
CONTAINMENT = {"contain", "container-type"}
SIZES = {"width", "height"}
MARGINS = {"margin-" + k for k in reference.SIDES}


def overflow_style(style, box, root):
    # Clipping alone must not disable sharing. Unlike hidden, clip must
    # keep both non-scrollable automatic minima even though it clips ink.
    overflow = style.get("overflow-x")
    if (not root and "template" in box and style.get("display") == "grid" and
            overflow in ("hidden", "clip") and style.get("overflow-y") == overflow and
            all(box.get(k) is (overflow == "hidden") for k in ("scrollable_x", "scrollable_y")) and
            not style.keys() & reference.BORDER):
        box["hidden"] = True
        return {k: v for k, v in style.items() if k not in ("overflow-x", "overflow-y")}
    return style


def _check_flow(left, right):
    if (left.get("vertical-align") != "top" or
            any(left.get(k) != right.get(k) for k in FLOW | MARGINS)):
        raise ValueError("different inline containment panel contexts")
    margins = [reference.length(left.get("margin-"+side, "0px")) for side in reference.SIDES]
    if any(v < 0 or not float(v).is_integer() for v in margins):
        raise ValueError("ambiguous panel margins")
    return margins


def _panel(nodes, styles, target, lanes):
    from . import diagram
    outer, child, leaf = styles
    rows = "grid-template-rows" in outer
    tracks = "grid-template-rows" if rows else "grid-template-columns"
    start = "grid-row-start" if rows else "grid-column-start"
    end = "grid-row-end" if rows else "grid-column-end"
    stack = "width" if rows else "height"
    if (outer.keys() - FLOW - MARGINS - {stack, tracks, "display", "position"} or
            outer.get("display") not in ("inline-grid", "inline-grid-lanes") or
            outer.get("position") != "relative" or boxes.px(outer.get(stack, "0px")) <= 0 or
            not re.fullmatch(r"\d+px \d+px", outer.get(tracks, "")) or
            child.keys() - FLOW - CONTAINMENT - SIZES - {tracks, "display", "background-color",
                                                       "position", start, end} or
            child.get("position") not in (None, "absolute") or
            child.get("display") not in ("grid", "grid-lanes") or child.get(tracks) != "subgrid" or
            child.get(start) != "1" or child.get(end) != "3" or
            any(boxes.px(child.get(k, "0px")) <= 0 for k in SIZES) or
            leaf.keys() - FLOW - {"background-color", stack, start} or leaf.get(start) not in ("1", "2")):
        raise ValueError("expected a definite shared axis and one placed leaf")
    child_lanes = child["display"] == "grid-lanes"
    outer_lanes = outer["display"] == "inline-grid-lanes"
    if ((child_lanes or outer_lanes) != lanes or lanes and "position" in child or
            child_lanes and leaf.get(stack) not in (child[stack], "100%") or
            not child_lanes and stack in leaf):
        raise ValueError("unsupported subgrid stacking context")
    margins = _check_flow(outer, target)
    frame = [reference.length(target.get(k, "")) for k in ("width", "height")]
    ink = reference.frame(target, 0, 0, *frame, [0]*4)
    if not ink or min(frame) <= 0:
        raise ValueError("missing inline reference fill")

    context = boxes.root_box({k: v for k, v in outer.items() if k not in MARGINS}, {"width": "800px"})
    context.update(grid_profile=int(lanes), formatting_context=True, lane_rows=rows,
                   outer_lanes=outer_lanes, child_lanes=child_lanes)
    item, box = boxes.dimensions(child), boxes.dimensions(leaf)
    item.update(template=boxes.declarations(child, boxes.GRID | CONTAINMENT), children=[box])
    diagram.decorate(nodes[1], {k: v for k, v in child.items() if k not in CONTAINMENT}, item, False)
    diagram.decorate(nodes[2], leaf, box, False)
    row = case(nodes[0]["line"], "reftest", boxes.template(outer), context=context, children=[item])
    row.update(property="grid-panel", expected_rectangles=ink, expected_frame=frame, panel_margins=margins)
    return row


def requests(test, styles, ref, ref_styles, name, flush, lanes):
    if (flush is not True or not ref or len(test) != len(ref)*3 or len(test) != len(styles)
            or len(ref) != len(ref_styles) or any(n["tag"] != "div" or n["text"].strip(reference.SPACE)
                                                  or "image" in n for n in test+ref)):
        raise ValueError("incomplete subgrid containment panels")
    rows = []
    for i, (node, target) in enumerate(zip(ref, ref_styles, strict=True)):
        j = i*3
        tree = test[j:j+3]
        if ([n["parent"] for n in tree] != [-1, j, j+1] or node["parent"] != -1 or
                i and tree[0].get("space_before") != node.get("space_before") or
                target.get("display") != "inline-block" or
                target.keys() - FLOW - MARGINS - SIZES - {"display", "background-color"}):
            raise ValueError("mismatched containment reference flow")
        row = _panel(tree, styles[j:j+3], target, lanes)
        row.update(reference=name, panel_index=i)
        rows.append(row)
    return rows
