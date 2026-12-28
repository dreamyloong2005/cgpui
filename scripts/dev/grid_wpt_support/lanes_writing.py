"""Native framed text in orthogonal and horizontal size-contained lanes."""
import re

from . import boxes, diagram, glyph_paint, reference
from .parsing_cases import case

_MARGINS = tuple("margin-" + side for side in reference.SIDES)
_DECOR = reference.BORDER | {"selected", "background-color"}
_LEAF = _DECOR | {"writing-mode"} | {"padding-" + side for side in reference.SIDES}


def _block(nodes, styles, i, fixed):
    outer, inner = nodes[i:i+2]
    frame, style = styles[i:i+2]
    if (outer["parent"] != -1 or inner["parent"] != i or outer["text"].strip(reference.SPACE) or
            any(n["tag"] != "div" or "image" in n or n.get("attrs", {}).keys() - {"class", "style", "id"}
                for n in (outer, inner)) or not re.fullmatch(r"[a-zA-Z]+", inner["text"]) or
            frame.get("width") != "max-content" or frame.keys() - _DECOR - {"width", *_MARGINS}):
        raise ValueError("expected a framed line without embedded objects")
    edges = tuple(reference.length(frame.get(k, "0px")) for k in _MARGINS)
    if any(m < 0 or not m.is_integer() for m in edges):
        raise ValueError("unexpected frame margins")
    context = dict(lane_writing=True, grid_profile=1, fixed_reference=fixed)
    diagram.decorate(outer, {k: v for k, v in frame.items() if k not in _MARGINS}, context, True)
    if "stroke_r" not in context:
        raise ValueError("missing painted frame")
    prefix = "" if fixed else "contain-intrinsic-"
    keys = {prefix + "width", prefix + "height"}
    if (not keys <= style.keys() or style.keys() - _LEAF - keys - (set() if fixed else {"display", "contain"}) or
            not fixed and (style.get("display") != "grid-lanes" or style.get("contain") != "size")):
        raise ValueError("expected independent physical size declarations")
    mode = style.get("writing-mode", "horizontal-tb")
    if mode not in ("vertical-rl", "vertical-lr", "horizontal-tb"):
        raise ValueError("unsupported line writing mode")
    child = boxes.dimensions(style, root=True)
    diagram.decorate(dict(inner, text=""), {k: v for k, v in style.items() if k in _LEAF}, child, True)
    for dim in ("width", "height"):
        extent = reference.length(style[prefix+dim])
        if extent <= 0:
            raise ValueError("expected positive physical extent")
        child[("" if fixed else "inner_") + dim] = extent
    label = dict(glyph_paint.label(inner["text"], {}), vertical=mode != "horizontal-tb",
                 vertical_rl=mode == "vertical-rl")
    row = case(inner["line"], "reftest", "" if fixed else boxes.template(style), "lane-frame",
               context=context, children=[child, label])
    return row, edges


def requests(test, styles, ref, ref_styles, name):
    if len(test) != 6 or len(ref) != 6 or len(styles) != 6 or len(ref_styles) != 6:
        raise ValueError("expected three writing mode frames")
    results = []
    for i in range(0, 6, 2):
        row, margins = _block(test, styles, i, False)
        target, expected = _block(ref, ref_styles, i, True)
        if margins != expected:
            raise ValueError("different containment frame margins")
        row.update(reference=name, reference_case=target, frame_margins=margins, frame_index=i//2)
        results.append(row)
    return results
