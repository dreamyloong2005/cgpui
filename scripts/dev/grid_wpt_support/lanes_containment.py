"""Independent size-contained column-lane blocks and their static matches."""
import re

from . import boxes, diagram, glyph_paint, lanes_bitmap, pixels, reference
from .parsing_cases import case

_INNER = {"contain-intrinsic-width", "contain-intrinsic-height"}
_PAINT = reference.BORDER | {"selected", "background-color"}
_SIZES = {"width", "height"}


def matches(styles, first):
    return (len(styles) - first in (1, 2) and styles[-1].get("display") == "grid-lanes"
            and styles[-1].get("contain") == "size" and _INNER <= styles[-1].keys())


def _length(value):
    if not re.fullmatch(r"\d+(?:\.\d+)?px", value):
        raise ValueError("expected a definite nonnegative contained block length")
    return reference.length(value)


def _split(nodes, styles):
    if (not 1 <= len(nodes) <= 2 or len(nodes) != len(styles) or
            any(n["tag"] != "div" or n["parent"] != i-1 or "image" in n or
                n.get("attrs", {}).keys() - {"class", "id", "style"} for i, n in enumerate(nodes))):
        raise ValueError("expected a single contained block or single-child frame")
    if len(nodes) == 2 and (styles[0].get("width") != "max-content" or
                            styles[0].keys() - _PAINT - {"width"} or
                            any(n["text"].strip(reference.SPACE) for n in nodes)):
        raise ValueError("unsupported max-content containment frame")
    return nodes[-1], styles[-1]


def _native(nodes, styles, flush):
    node, style = _split(nodes, styles)
    if (style.get("display") != "grid-lanes" or style.get("contain") != "size" or
            not _INNER <= style.keys() or style.keys() - _PAINT - _SIZES - _INNER - {"display", "contain"}):
        raise ValueError("unsupported contained grid-lanes block")
    if "width" in style and style["width"] not in ("min-content", "max-content", "fit-content"):
        _length(style["width"])
    if "height" in style:
        _length(style["height"])
    body = {"width": "800px" if flush else "784px"}
    wrapped = len(nodes) == 2
    # An auto width fills the body, but the max-content frame is itself
    # sized by its single child's contribution. Leave that axis indefinite.
    target = boxes.dimensions(style, root=True) if wrapped else boxes.root_box(style, body)
    target.update(inner_width=_length(style["contain-intrinsic-width"]),
                  inner_height=_length(style["contain-intrinsic-height"]))
    paint = {k: v for k, v in style.items() if k in _PAINT}
    diagram.decorate(dict(node, text=""), paint, target, True)
    children = []
    if wrapped:
        context = dict(max_content_frame=True)
        diagram.decorate(nodes[0], styles[0], context, True)
        if "resize_containment" in node:
            w, h = node["resize_containment"]
            target.update(updated_width=_length(w), updated_height=_length(h))
        children.append(target)
    else:
        context = target
        if node["text"].strip(reference.SPACE):
            if "width" not in target:
                raise ValueError("indefinite anonymous lane label width")
            children.append(glyph_paint.label(
                node["text"], {"default_family": node["default_family"]}
                if node.get("default_family") else {}))
    context.update(lane_containment=True, grid_profile=1)
    return case(node["line"], "reftest", boxes.template(style), context=context, children=children)


def _expected(nodes, styles, flush):
    node, style = _split(nodes, styles)
    if ("height" not in style or style.keys() - _PAINT - _SIZES - {"contain"}
            or style.get("contain") not in (None, "size")):
        raise ValueError("expected an independent fixed-height match")
    _length(style["height"])
    clean = {k: v for k, v in style.items() if k != "contain"}
    if "width" in clean:
        _length(clean["width"])
    if node["text"].strip(reference.SPACE):
        # A single anonymous block line in a definite-height container.
        # Preserve overflowing text in both native glyph streams.
        if "width" in clean:
            raise ValueError("unsupported contained reference text width")
        return dict(reference_case=diagram.request(
            [dict(node, text=""), dict(node, attrs={}, parent=0)], [dict(clean, display="grid"), {}],
            0, flush=flush))
    if len(nodes) == 2:
        # Width of a max-content block with one definite content-box
        # child. Borders belong to the child's outer contribution.
        used = _length(clean.get("width", "")) + sum(_length(clean.get("border-"+d+"-width", "0px"))
                                                     for d in ("left", "right"))
        css = [dict(styles[0], width=f"{used:g}px"), clean]
    else:
        if "width" not in clean:
            boundary = sum(_length(clean.get("border-"+d+"-width", "0px")) for d in ("left", "right"))
            clean["width"] = f"{max(0, (800 if flush else 784)-boundary)}px"
        css = [clean]
    expected = reference.rectangles(nodes, css)
    if not pixels.compare([], expected)["differing_pixels"]:
        raise ValueError("blank containment reference")
    return dict(expected_rectangles=expected)


def pair(test, styles, ref, ref_styles, name, flush):
    if not flush and "image" in test[0]:
        return lanes_bitmap.pair(test, styles, ref, ref_styles, name)
    result = _native(test, styles, flush)
    expected = _expected(ref, ref_styles, flush)
    if glyph_paint.has_labels(result) != ("reference_case" in expected):
        raise ValueError("incompatible contained text contexts")
    return dict(result, reference=name, backdrop=[], **expected)
