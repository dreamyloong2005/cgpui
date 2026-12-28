"""Stacked Grid and ordinary block pairs containing a single Ahem square."""
from . import boxes, diagram, reference
from .parsing_cases import case

SIZE = {"width", "height", "selected", "background-color", "writing-mode", "direction"}
FRAME = SIZE | {"position"} | reference.BORDER | {"padding-" + side for side in reference.SIDES}
ITEM = SIZE | {"font-size", "font-family", "line-height", "color"} | {"margin-" + side for side in reference.SIDES}
PLACEMENT = {"grid-" + axis + "-" + edge for axis in ("column", "row") for edge in ("start", "end")}


def matches(nodes, styles, ref, target):
    return (len(nodes) == len(ref) == 2 and target[0].get("display", "block") == "block" and
            styles[0].get("position") == target[0].get("position") == "relative" and
            nodes[1]["text"] == ref[1]["text"] == "X" and
            styles[1].get("font-family") == target[1].get("font-family") == "Ahem")


def _validate(nodes, styles, grid):
    outer, item = styles
    wm = outer.get("writing-mode")
    if ([node["parent"] for node in nodes] != [-1, 0] or any(node["tag"] != "div" for node in nodes)
            or nodes[0]["text"].strip(reference.SPACE) or outer.keys() - FRAME -
            ({"display", "grid-template-columns"} if grid else set()) or item.keys() - ITEM - PLACEMENT
            or outer.get("direction") not in (None, "rtl") or wm not in (None, "vertical-rl", "vertical-lr")
            or outer.get("direction") != item.get("direction") or wm != item.get("writing-mode")
            or any(not {"width", "height", "background-color"} <= s.keys() for s in styles)
            or reference.length(item.get("font-size", "16px")) <= 0
            or item.get("font-size") != item.get("line-height") or
            grid and (outer.get("display") != "grid" or "grid-template-columns" not in outer)):
        raise ValueError("unsupported writing-mode frame")
    return wm is not None, wm == "vertical-rl", outer.get("direction") == "rtl"


def request(nodes, styles):
    _, _, rtl = _validate(nodes, styles, True)
    frame, style = styles
    context = boxes.dimensions(frame, True)
    diagram.decorate(nodes[0], frame, context, True)
    run = boxes.dimensions(style) | boxes.text_run(nodes[1]["text"], style)
    # The only Latin letter forms one LTR bidi run. RTL shifts that run
    # to inline-end without reversing glyphs or changing its metrics.
    diagram.decorate(nodes[1], {k: v for k, v in style.items() if k != "direction"}, run, False)
    run.update(rtl_word=rtl)
    return case(nodes[0]["line"], "reftest", boxes.template(frame), context=context, children=[run])


def rectangles(nodes, styles):
    vertical, rl, rtl = _validate(nodes, styles, False)
    frame, style = styles
    border = [reference.length(frame.get(f"border-{d}-width", "0px")) for d in reference.SIDES]
    top, right, bottom, left = [v + reference.length(frame.get("padding-" + d, "0px"))
                                for d, v in zip(reference.SIDES, border, strict=True)]
    mt, mr, mb, ml = [reference.length(style.get("margin-" + d, "0px")) for d in reference.SIDES]
    width, height = (reference.length(frame[k]) for k in ("width", "height"))
    w, h = (reference.length(style[k]) for k in ("width", "height"))
    em = reference.length(style["font-size"])
    if (min(mt, mr, mb, ml) < 0 or min(w, h) < em or width < w + ml + mr or height < h + mt + mb
            or not vertical and not top and mt):
        raise ValueError("overlapping block or collapsing margin")
    # Ordinary non-replaced block layout: fully specified inline lengths
    # discard the end margin and the first child starts at block-start.
    x_end, y_end = rl if vertical else rtl, vertical and rtl
    x = left + (width - mr - w if x_end else ml)
    y = top + (height - mb - h if y_end else mt)
    result = reference.frame(frame, 0, 0, left + width + right, top + height + bottom, border)
    result.extend(reference.frame(style, x, y, w, h, [0]*4))
    ink = reference.color(style.get("color", "rgb(0, 0, 0)"))
    if not ink:
        raise ValueError("transparent Ahem square")
    result.append([x + (w-em if x_end else 0), y + (h-em if y_end else 0), em, em, *ink])
    return result
