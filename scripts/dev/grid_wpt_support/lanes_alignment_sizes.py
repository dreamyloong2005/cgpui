"""Grid-lanes alignment after size containment, stretch, and ratio clamping."""
from . import boxes, diagram, lanes_contained_panels, lanes_diagram, reference
from .reftest_header import caption

GROUP = "grid-lanes/alignment/"
CONTAIN = GROUP+"grid-lanes-align-content-contain-size-001.html"
RATIO = GROUP+"grid-lanes-content-distribution-001.html"
STRETCH = GROUP+"column-align-items-005.html"


def _contained(nodes, styles, ref, css, name):
    if len(nodes) != 6 or len(ref) != 6:
        raise ValueError("expected two pairs of floated panels")
    rows = []
    line = 0
    for i in (0, 3):
        root, other = styles[i].copy(), css[i].copy()
        if root.pop("float") != "left" or other.pop("float") != "left" or root["width"] != other["width"]:
            raise ValueError("different containment floats")
        margin = root.pop("margin-right")
        line += boxes.px(margin) + boxes.px(root["width"])
        if margin != other.pop("margin-right") or boxes.px(margin) < 0 or line > 784:
            raise ValueError("unexpected containment float advance")
        row = lanes_contained_panels._panel(nodes, [*styles[:i], root, *styles[i+1:]], i, i+3, True)
        group = ref[i:i+3]
        if (group[0]["parent"] != -1 or any(n["parent"] != i for n in group[1:]) or
                any(n["text"].strip() for n in group) or other.get("position") != "relative" or
                any(s.get("position") != "absolute" for s in css[i+1:i+3])):
            raise ValueError("expected two absolutely positioned references")
        subtree = [group[0], *(dict(n, parent=0) for n in group[1:])]
        rects = reference.rectangles(subtree, [other, *css[i+1:i+3]])
        if len(rects) != 3:
            raise ValueError("unexpected containment reference paint")
        rows.append(row | dict(reference=name, expected_rectangles=rects, panel_index=len(rows)))
    return rows


def _ratio(nodes, styles, ref, css, name):
    a, i = caption(nodes, styles)
    b, j = caption(ref, css)
    if (not a or a != b or len(nodes) != i+2 or len(ref) != j+1 or nodes[i+1]["parent"] != i or
            styles[i].keys() != {"selected", "display", "width", "max-width", "aspect-ratio",
                                 "grid-template-rows", "fit-tolerance", "align-content"} or
            styles[i+1].keys() != {"width", "height", "background-color", "selected"} or
            any(n["text"].strip() or n["tag"] != "div" for n in nodes[i:]+ref[j:])):
        raise ValueError("unexpected ratio alignment frame")
    frame = styles[i].copy()
    ratio = frame.pop("aspect-ratio")
    row = lanes_diagram.request(nodes, [*styles[:i], frame, styles[i+1]], i, False)
    rects = reference.rectangles(ref[j:], css[j:])
    return [row | dict(reference=name, expected_rectangles=rects, property="lane-tolerance-ratio",
                       to="aspect-ratio:"+ratio)]


def _stretch(nodes, css, lane):
    root = css[0]
    if (len(nodes) != (8 if lane else 9) or nodes[0]["parent"] != -1 or
            any(n["tag"] not in ("div", "item") or "image" in n for n in nodes) or
            root.get("align-items") != "stretch" or root.get("display") != ("grid-lanes" if lane else "grid")):
        raise ValueError("expected a labelled stretch grid")
    styles = [dict(s) for s in css]
    frame = styles[0]
    width = boxes.root_box(frame, {"width": "800px"})["width"]
    if any(frame.pop("margin-"+d, None) != "5px" for d in reference.SIDES):
        raise ValueError("unexpected stretch panel margin")
    frame.update(width=f"{width:g}px", display="grid")
    # A single unpositioned block with no margins, borders or padding.
    # Native nested grids keep the actual percentage unresolved across
    # the parent's intrinsic probe and final definite stretch pass.
    wrapped = set()
    for i in range(1, len(nodes)):
        j = nodes[i]["parent"]
        if j == 0:
            continue
        if (j <= 0 or nodes[j]["parent"] != 0 or j in wrapped or nodes[j]["text"].strip() or
                styles[i].get("height") not in ("50%", "80px") or styles[i].keys() - reference.TEXT -
                {"height", "background-color"} - {"border-"+d+"-color" for d in reference.SIDES}):
            raise ValueError("unexpected nested stretch subject")
        styles[j].update({"display": "grid", "align-items": "start"})
        wrapped.add(j)
    if len(wrapped) != (2 if lane else 3):
        raise ValueError("missing stretch subjects")
    row = diagram.request(nodes, styles, 0, flush=True)
    if lane:
        row["declarations"] = boxes.template(root)
        row["context"].update(grid_profile=1, lane_tree=True)
    return row


def requests(nodes, styles, ref, css, name, path, flush):
    if flush is not (path == STRETCH):
        raise ValueError("unexpected alignment frame viewport")
    if path == CONTAIN:
        return _contained(nodes, styles, ref, css, name)
    if path == RATIO:
        return _ratio(nodes, styles, ref, css, name)
    row = _stretch(nodes, styles, True)
    return [row | dict(reference=name, reference_case=_stretch(ref, css, False))]
