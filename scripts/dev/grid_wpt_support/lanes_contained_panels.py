"""Size-contained panels with explicit tracks, overflowing items and block captions."""
import re

from . import boxes, diagram, glyph_paint, reference
from .parsing_cases import case
from .reftest_header import caption

PATH = re.compile(r"grid-lanes/intrinsic-sizing/grid-lanes-contain-intrinsic-size-"
                  r"(?:01[45]|(?:row|column|logical)-\d+)\.html")
PAINT = {"selected", "background-color", "border-radius"} | {"padding-"+s for s in reference.SIDES}
INNER = {"contain-intrinsic-width", "contain-intrinsic-height"}
TRACKS = {"grid-template-rows", "grid-template-columns"}


def _length(css):
    if not re.fullmatch(r"\d+(?:\.\d+)?px", css):
        raise ValueError("expected a fixed containment length")
    return reference.length(css)


def _leaf(node, style, stacking):
    if (style.keys() - PAINT - {"width", "height", "opacity"} or
            style.get("opacity") not in (None, "0.5") or
            any(_length(style[k]) <= 0 for k in ("width", "height") if k in style)):
        raise ValueError("unsupported contained leaf")
    box = boxes.dimensions(style)
    text = re.sub(r"[ \t\n\r\f]+", " ", node["text"].strip(reference.SPACE))
    if text:
        if (stacking == "width" or "opacity" in style or len(text) > 64 or
                stacking and not ({"width", "height"} & style.keys())):
            raise ValueError("unexpected contained text layout")
        box.update(glyph_paint.label(text.removesuffix("."), style))
        if text.endswith("."):
            box[f"text_char_{len(text)-1}"] = ord(".")
    elif stacking and stacking not in style:
        raise ValueError("indefinite stacking contribution")
    diagram.decorate(node, {k: v for k, v in style.items() if k in diagram.FIELDS}, box, False)
    if "fill_r" not in box:
        raise ValueError("unpainted contained leaf")
    box.update(radius=_length(style.get("border-radius", "0px")), opacity=float(style.get("opacity", "1")))
    return box


def _panel(nodes, styles, start, end, lanes):
    node, style = nodes[start], styles[start]
    fields = PAINT | INNER | TRACKS | reference.BORDER | {"width", "height", "display", "position",
             "min-width", "max-width", "row-gap", "column-gap", "contain", "writing-mode", "margin-bottom",
             "align-content"}
    if (style.keys() - fields or style.get("display") != ("grid-lanes" if lanes else "grid") or
            style.get("position", "relative") != "relative" or node["text"].strip() or
            style.get("contain") not in (("size", "inline-size") if lanes else (None, "size")) or
            not lanes and "contain" not in style and (INNER & style.keys() or "width" not in style) or
            lanes and len(style.keys() & TRACKS) > 1 or
            "writing-mode" in style and (end != start+1 or style["writing-mode"] != "vertical-lr")):
        raise ValueError("unexpected contained panel style")
    for i in range(start, end):
        n = nodes[i]
        if (n["tag"] != "div" or "image" in n or n["attrs"].keys() - {"style", "id", "class"} or
                n["parent"] != (-1 if i == start else start)):
            raise ValueError("unexpected contained panel tree")
    for k in ("min-width", "max-width", "height", "width"):
        if k in style and not (k == "width" and style[k] in ("min-content", "max-content")):
            _length(style[k])
    rows = "grid-template-rows" in style
    if "min-width" in style or "max-width" in style:
        if rows or "width" in style:
            raise ValueError("unexpected contained width limits")
    s = {k: v for k, v in style.items() if k in diagram.FIELDS and k != "margin-bottom"}
    box = boxes.root_box(s, {"width": "784px"})
    diagram.decorate(node, s, box, True)
    for key in INNER & style.keys():
        box["inner_" + key.rsplit("-", 1)[1]] = _length(style[key])
    border = {box.get("border_"+side, 0) for side in reference.SIDES}
    if len(border) != 1 or "fill_r" not in box and not box.get("border_top"):
        raise ValueError("expected a visible uniform panel")
    box["radius"] = _length(style.get("border-radius", "0px"))
    if lanes:
        box.update(grid_profile=1, lane_rows=rows)
    css = ";".join(filter(None, (boxes.template(style), boxes.declarations(style, {"contain"}))))
    stacking = ("width" if rows else "height") if lanes else None
    children = [_leaf(nodes[i], styles[i], stacking) for i in range(start+1, end)]
    return case(node["line"], "reftest", css, context=box, children=children, property="contained-panel")


def _groups(nodes, styles, lanes):
    i = 0
    while i < len(nodes):
        heading = None
        if nodes[i]["tag"] == "p":
            heading, count = caption(nodes[i:], styles[i:])
            if count != 1:
                raise ValueError("expected one plain block caption")
            i += count
        end = i+1
        while end < len(nodes) and nodes[end]["parent"] != -1:
            end += 1
        margin = _length(styles[i].get("margin-bottom", "0px"))
        yield heading, margin, _panel(nodes, styles, i, end, lanes)
        i = end


def _logical(nodes, styles, ref, ref_styles, name):
    left, i = caption(nodes, styles)
    right, j = caption(ref, ref_styles)
    if (not left or left != right or len(nodes) != i+2 or len(ref) != j+1 or
            "writing-mode" not in styles[i] or "margin-bottom" in styles[i]):
        raise ValueError("expected an orthogonal panel and fixed sibling")
    result = _panel(nodes, styles, i, i+1, True)
    for tree, css in ((nodes, styles), (ref, ref_styles)):
        n = tree[-1]
        if (n["tag"] != "div" or "image" in n or n["parent"] != -1 or n["text"].strip() or
                css[-1].keys() - {"width", "height", "background-color", "selected"}):
            raise ValueError("unsupported fixed logical match")
    result.update(reference=name, following=reference.rectangles(nodes[-1:], styles[-1:]),
                  expected_rectangles=reference.rectangles(ref[-1:], ref_styles[-1:]))
    if not result["following"] or not result["expected_rectangles"]:
        raise ValueError("missing logical match paint")
    return result


def requests(nodes, styles, ref, ref_styles, name):
    if any("writing-mode" in s for s in styles):
        return [_logical(nodes, styles, ref, ref_styles, name)]
    results = []
    for a, b in zip(_groups(nodes, styles, True), _groups(ref, ref_styles, False), strict=True):
        if a[:2] != b[:2]:
            raise ValueError("different containment captions or block advances")
        results.append(a[2] | dict(reference=name, reference_case=b[2], frame_index=len(results)))
    if not 1 <= len(results) <= 16:
        raise ValueError("invalid containment frame count")
    return results
