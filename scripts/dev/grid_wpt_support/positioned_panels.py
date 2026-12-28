"""Positioned Grid in a floated padding context, with explicit external layers."""
from . import backdrop, diagram, float_diagrams, reference


def _layers(nodes, styles, indices, owner):
    rects = []
    for i in indices:
        node, s = nodes[i], styles[i]
        backdrop.check_block(node, s, owner, {"left", "top"})
        rect = [reference.length(s[k]) for k in ("left", "top", "width", "height")]
        rects.extend(reference.frame(s, *rect, [0]*4))
    if not rects or not float_diagrams.contained(rects):
        raise ValueError("missing or clipped external positioning layer")
    return rects


def _context(nodes, styles, first, native):
    if (styles[first] != {"position": "relative", "float": "left", "selected": True} or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) or "image" in n for n in nodes[first:])):
        raise ValueError("expected empty boxes in a relative float")
    # Relative floats prevent parent/child margin collapse. The test
    # underlays precede a relative Grid; the match overlays follow a
    # static block. Neither group alters the one in-flow box's advance.
    anchors = [i for i in range(first+1, len(styles)) if styles[i].get("position") != "absolute"]
    if len(anchors) != 1 or nodes[anchors[0]]["parent"] != first:
        raise ValueError("expected one in-flow frame in the float")
    index = anchors[0]
    style = dict(styles[index])
    top, right, bottom, left = [reference.length(style.pop("margin-"+d, "0px")) for d in reference.SIDES]
    if min(top, right, bottom, left) < 0:
        raise ValueError("negative float contents margin")
    if native:
        layers = _layers(nodes, styles, range(first+1, index), first)
        if (style.get("display") != "grid" or style.get("position") != "relative" or
                style.keys() & set(reference.SIDES) or index+1 == len(nodes) or
                any(n["parent"] != index for n in nodes[index+1:]) or
                any("z-index" in s for s in styles[index+1:])):
            raise ValueError("expected relative Grid with only absolute leaves")
        tree = [dict(nodes[index], parent=-1)] + [dict(n, parent=0) for n in nodes[index+1:]]
        request = diagram.request(tree, [style, *styles[index+1:]], 0)
        request["context"].update(shift_x=left, shift_y=top)
        request["backdrop"] = layers
        return request
    if (index != first+1 or style.keys() - reference.BLOCK or style.get("display", "block") != "block"
            or style.keys() & {"box-sizing", "position", *reference.SIDES}):
        raise ValueError("unsupported static reference frame")
    border = [reference.length(style.get(f"border-{d}-width", "0px")) for d in reference.SIDES]
    edges = [b+reference.length(style.get("padding-"+d, "0px")) for b, d in zip(border, reference.SIDES)]
    w, h = (reference.length(style.get(k, "")) for k in ("width", "height"))
    rects = reference.frame(style, left, top, w+edges[1]+edges[3], h+edges[0]+edges[2], border)
    return rects + _layers(nodes, styles, range(index+1, len(styles)), first)


def pair(nodes, styles, first, ref, css, other, name):
    request = _context(nodes, styles, first, True)
    request.update(reference=name, expected_rectangles=_context(ref, css, other, False), positioned_tile=0)
    return request
