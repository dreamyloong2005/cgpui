"""Verify the diagram origin from computed (not used) document styles."""
from . import reference


def _canvas(style):
    # Computed fonts are present on the descendants that actually draw
    # text. A white canvas is already the initial comparison surface.
    return {k: v for k, v in style.items() if k not in ("font-size", "font-family", "line-height")
            and not (k == "background-color" and v == "rgb(255, 255, 255)")}


def origin(styles, *, diagram=False):
    """Return flush/default, or the four explicit diagram body margins."""
    if not styles:
        raise ValueError("empty diagram document")
    doc, body = styles[0].pop("wrapper", ({}, {}))
    if diagram:
        doc, body = _canvas(doc), _canvas(body)
    if doc:
        raise ValueError("styled document element")
    # Overflow propagated to the viewport clips at the comparison edges.
    if body.get("overflow-x") == body.get("overflow-y") == "hidden":
        body = {k: v for k, v in body.items() if k not in ("overflow-x", "overflow-y")}
    if body == {"margin-" + side: "0px" for side in reference.SIDES}:
        return True
    if diagram and body.keys() == {"margin-" + side for side in reference.SIDES}:
        margins = tuple(reference.length(body["margin-" + k]) for k in reference.SIDES)
        if all(0 <= m and float(m).is_integer() for m in margins):
            return margins
    if body:
        raise ValueError("unsupported body style")
    return False


def inset_pair(nodes, styles, ref, ref_styles, name, margins, lanes):
    """Keep negative overflow visible inside the authored body margins.

    Restrict this path to a single normal-flow native root per document.
    Shift both trees *before* paint; do not translate pre-clipped images.
    """
    from . import diagram, lanes_diagram, protocol
    top, right, _, left = margins
    parent = {"width": f"{max(0, 800-left-right)}px"}

    def tree(elements, css, lane):
        if (css[0].get("display") not in (("grid-lanes", "inline-grid-lanes") if lane
                                          else ("grid", "inline-grid")) or
                css[0].keys() & {"position", "float", "direction", "writing-mode", "vertical-align"} or
                any(s.get("position") in ("fixed", "absolute") for s in css)):
            raise ValueError("unsupported inset document")
        if lane:
            if "fit-content" in css[0].values():
                raise ValueError("unsupported inset fit-content")
            item = lanes_diagram.request(elements, css, 0, False, parent)
        else:
            item = diagram.request(elements, css, 0, parent=parent)
        item["context"].update(shift_x=left, shift_y=top)
        return item

    result = tree(nodes, styles, lanes)
    target = tree(ref, ref_styles, lanes and ref_styles[0].get("display") in ("grid-lanes", "inline-grid-lanes"))
    if protocol.request(0, result) == protocol.request(0, target):
        raise ValueError("indistinguishable native Grid requests")
    result.update(reference=name, reference_case=target, backdrop=[])
    return result


def rectangles(nodes, styles):
    """Absolute, independently sized boxes with explicit viewport offsets."""
    result = []
    for node, style in zip(nodes, styles, strict=True):
        if (node["parent"] != -1 or node["tag"] != "div" or node["text"].strip(reference.SPACE)
                or style.get("position") != "absolute" or "image" in node
                or style.keys() - {"position", "top", "left", "width", "height",
                                   "selected", "background-color"}
                or not {"left", "top", "width", "height"} <= style.keys()):
            raise ValueError("unsupported viewport reference")
        rect = [reference.length(style[k]) for k in ("left", "top", "width", "height")]
        result.extend(reference.frame(style, *rect, [0] * 4))
    return result
