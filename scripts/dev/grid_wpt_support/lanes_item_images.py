"""Replaced children in a minmax(auto, 0) lane, including border overflow."""

from . import boxes, diagram, lanes_diagram, reference
from .parsing_cases import case
from .reftest_header import caption

IMAGE = {"image_width", "image_height", "image_r", "image_g", "image_b"}
TEMPLATE = {"grid-template-columns", "grid-template-rows"}


def _frame(nodes, styles, lane):
    root, img, *sibling = styles
    axis = root.keys() & TEMPLATE
    if (len(axis) != 1 or root[next(iter(axis))] != "minmax(auto, 0px)" or
            root.keys() - TEMPLATE - reference.BORDER - {"width", "height", "display", "selected"} or
            root.get("display") != ("inline-grid-lanes" if lane else "inline-grid") or
            [n["tag"] for n in nodes] != ["div", "img"] + ["div"] * len(sibling) or
            any(n["text"].strip() for n in nodes) or nodes[1].get("image", {}).keys() != IMAGE or
            img.keys() - reference.BORDER - {"overflow-x", "overflow-y", "selected", "align-self", "justify-self"} or
            any(img.get("overflow-" + k) != "clip" for k in "xy")):
        raise ValueError("unexpected minmax image frame")
    if sibling:
        key = "width" if "grid-template-columns" in root else "height"
        if (not lane or len(sibling) != 1 or root.get(key) != "200px" or
                sibling[0].keys() != {"aspect-ratio", "background-color", "selected"} or
                sibling[0]["aspect-ratio"] != "1 / 1" or img.keys() & reference.BORDER):
            raise ValueError("expected an empty square after the natural image")
    elif (img.get("align-self") not in ("stretch", "start") or img["align-self"] != img.get("justify-self") or
          root.keys() & {"width", "height"} or not all(
              s.get(f"border-{side}-width") == w for side in reference.SIDES
              for s, w in ((root, "5px"), (img, "2px")))):
        raise ValueError("expected a bordered image and inline grid")
    if not lane:
        return diagram.request(nodes, styles, 0)
    context = boxes.root_box(root, {})
    lanes_diagram.options(root, context, False)
    context["lane_minmax_image"] = True
    diagram.decorate(nodes[0], root, context, True)
    children = []
    for node, style in zip(nodes[1:], styles[1:], strict=True):
        child = boxes.dimensions(style)
        diagram.decorate(node, style, child, False)
        children.append(child)
    return case(nodes[0]["line"], "reftest", boxes.template(root), context=context, children=children)


def requests(nodes, styles, ref, css, name):
    head, i = caption(nodes, styles)
    other, j = caption(ref, css)
    if head != other:
        raise ValueError("different image captions")
    if i:
        if [n["parent"] for n in nodes[i:]] != [-1, i, i]:
            raise ValueError("unexpected lane image tree")
        row = _frame(nodes[i:], styles[i:], True)
        return [row | dict(reference=name, expected_rectangles=reference.rectangles(ref[j:], css[j:]))]
    if (any([n["parent"] for n in tree] != [-1, 0, -1, -1, 3] or tree[2]["tag"] != "div" or
            tree[2]["text"].strip() for tree in (nodes, ref)) or
            styles[2] != css[2] or css[2] != {"height": "10px", "selected": True}):
        raise ValueError("expected two image panels with a common spacer")
    # Both roots have four solid borders: compare the entire ink, including
    # the second image's overflow, not a crop to the grid content area.
    rows = []
    for k in (0, 3):
        a, b = dict(styles[k]), dict(css[k])
        align = a.pop("vertical-align", None)
        if align != b.pop("vertical-align", None) or align not in (None, "top"):
            raise ValueError("different image panel alignment")
        row = _frame([nodes[k], dict(nodes[k+1], parent=0)], [a, styles[k+1]], True)
        target = _frame([ref[k], dict(ref[k+1], parent=0)], [b, css[k+1]], False)
        rows.append(row | dict(reference=name, reference_case=target, panel_index=len(rows)))
    return rows
