"""Separate native inputs from paint metadata for plain rectangular scenes."""
import re
from .geometry_boxes import EDGES, FLEX, available, native_box, pixels
from .square_local import container
from .square_flow import flow, float_basis, deferred_sizes
from .square_brushes import _paint, color, decorate
from .square_events import removed_runs
from . import square_glyphs, square_transparency


def _fixed(box, style):
    # Non-flex support boxes are ordinary definite siblings, not queries.
    allowed = {"width", "height", "style", "absolute", "float_left", "margin_left", "margin_top",
               "relative_left", "relative_top", "left", "top"}
    if (box.keys() - allowed or not {"width", "height"} <= box.keys() or box["style"]
            or style.get("float") not in (None, "left")):
        raise ValueError("ordinary sibling needs external layout")
    return [box.get("relative_left", 0), box.get("relative_top", 0), box["width"], box["height"]]


def build(first, source, styles, images):
    nodes = source["nodes"]
    if not styles or len(nodes) != len(styles):
        raise ValueError("missing styles")
    body, margins = container(styles, first)
    for s in styles[:first]:
        if s.keys() - {"wrapper", "margin-top", "margin-bottom", "font-weight", "display", "selected"}:
            raise ValueError("styled caption")
    if not images and (glyphs := square_glyphs.run(nodes, styles, first, color)):
        return glyphs
    nodes, styles, images = flow(first, nodes, styles, images)
    boxes, layers, inputs = [], [], []
    for i in range(first, len(nodes)):
        n, s = nodes[i], styles[i]
        parent = n["parent"]
        root = parent == -1
        if not root and (parent < first or not layers or "index" not in layers[-1]):
            raise ValueError("non-flex wrapper")
        if s.get("float") not in ("left", None) or "clear" in s:
            raise ValueError("unsupported float")
        if "z-index" in s and "position" not in s and (root or styles[parent].get("display") not in FLEX):
            raise ValueError("z-index outside local stacking context")
        css = {k: v for k, v in s.items() if k != "background-image"}
        b = native_box(n, css, {} if root else styles[parent], root)
        if b.get("flex") and b.get("float_left") and "width" not in s:
            b["shrink_to_fit"] = True
        if s.get("display") == "inline-flex":
            b["inline_block"] = True
        if (not root and s.get("font-size") == "0px" and s.get("line-height", "0px") != "0px"
                and s.get("display", "block") == "block" and n.get("offsets")):
            atom = styles[i+1]
            if (len(n["offsets"]) != 1 or nodes[i+1].get("offsets") or
                    atom.get("display") != "inline-block" or atom.keys() - {
                        "display", "writing-mode", "text-orientation", "font-size", "line-height", "selected"}):
                raise ValueError("nonempty zero-font inline formatting context")
            b["empty_line_height"] = pixels(s["line-height"])
        deferred_sizes(n, s, styles[parent], b, root)
        ink = decorate(b, s, images.get(i))
        square_transparency.attach(n, s, b, ink, images.get(i))
        if re.fullmatch(r"[a-z]\d", n["text"]) and s.get("font-family") == "Ahem" and s.get("color") == s.get("background-color"):
            ink["word"] = b["max_content"], b["line_height"]
            ink["word_label"] = n["text"]
        if images.get(i) is not None and "padding-left" in s:
            if root or ink["edges"] or "background-color" in s:
                raise ValueError("unsupported image padding")
            ink["image_padding"] = s["padding-left"], styles[parent].get("writing-mode", "").startswith("vertical")
        ink["image"] = "image" in n
        if (not ink["image"] and s.get("overflow-x") == s.get("overflow-y")
                and s.get("overflow-y") in ("hidden", "clip", "auto")):
            ink["clip"] = True
        z = int(s.get("z-index", 0))
        ink["relative"] = s.get("position") == "relative"
        if not root:
            ink.update(z=z, parent=parent - (i-len(layers[-1]["ink"])), positioned="position" in s or "z-index" in s,
                       stack="z-index" in s or s.get("order", "0") != "0" or "absolute" in b)
        if root:
            if any("margin-" + side in s and not s["margin-" + side].endswith("px") for side in EDGES):
                raise ValueError("root margin")
            layer = dict(ink=[ink], floating=s.get("float") == "left", absolute="absolute" in b,
                         offset=[b.get("margin_" + side, 0) for side in EDGES],
                         level=(z, "position" in s))
            if s.get("display") in FLEX:
                if any(side in s for side in EDGES):
                    raise ValueError("positioned flex root")
                available(b, s, body, margins)
                if b.get("absolute") and "width" not in s:
                    b["shrink_to_fit"] = True
                float_basis(b, s, layers)
                layer["index"] = len(boxes)
                boxes.append(b)
            else:
                layer["fixed"] = _fixed(b, s)
                if layer["absolute"] and ("left" in b or "top" in b):
                    raise ValueError("absolute sibling not at static origin")
            layers.append(layer)
        else:
            inputs[parent-first].setdefault("children", []).append(b)
            layers[-1]["ink"].append(ink)
        inputs.append(b)
    if not boxes:
        raise ValueError("no CSS Flex root")
    removed_runs(first, nodes, styles, inputs)
    return boxes, layers
